"""Generate WOF's two MCM locales and optional Papyrus actions.

Both overlays use the same ModSetting IDs and defaults. The current Korean
translation pack uses sLanguage=en, so a locale is a config.json override.
The Python generator is the source for the small global-only script as well.
No quest, plugin, event registration, or saved script instance is involved.
"""
from __future__ import annotations

import argparse
if __package__:
    from . import motion_lab66 as lab
else:
    import motion_lab66 as lab
import configparser
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
MOD = "WastelandOmnimovement"
CONFIG = Path("MCM/Config") / MOD
KO = ROOT / "mcm"
EN = ROOT / "mcm_en"
SCRIPT = "WOFSettings"
PEX = KO / "Scripts" / (SCRIPT + ".pex")
SOURCE = ROOT / "tools" / (SCRIPT + ".psc")
USER_SPEED_KEYS = ("iWalk", "iCrouch", "iADS", "iRun", "iSprint", "iTactical")
SLIDE_CUSTOM_KEYS = ("iSlideEntryBlendMs", "iSlideGlideMs", "iTacSlideGlideMs",
                     "iSlideExitBlendMs", "fSlideTargetMeters", "fTacSlideTargetMeters", "iSlideBrake")
JOINTS = (("Pelvis", "골반", "Pelvis"), ("Spine1", "척추 1", "Spine 1"),
          ("Spine2", "척추 2", "Spine 2"), ("Neck", "목", "Neck"),
          ("LeftClavicle", "왼쪽 쇄골", "Left clavicle"),
          ("RightClavicle", "오른쪽 쇄골", "Right clavicle"))
TYPES = {"i": "Int", "b": "Bool", "f": "Float", "s": "String"}
CAMERA_PAGES = range(15, 28)
SHARE_SOURCE = SOURCE.with_name("WOFShare.psc")
SHARE_PEX = PEX.with_name("WOFShare.pex")
SHARE_SCHEMA = ROOT / "config/share8.json"
RELEASE = "1.0.0 E8.0"
AUTHOR = (
    "WOF 제작자 rtg가 실제 게임 플레이와 반복적인 테스트를 통해 직접 조정한 설정입니다.\n\n"
    "이동 속도, 신체 관성, 슬라이딩, 카메라 위치 및 사격 연출을 포함한 제작자의 전체 게임플레이 설정을 적용합니다.\n\n"
    "어떤 설정을 선택해야 할지 모르겠다면 이 프리셋을 권장합니다.",
    "A complete gameplay preset personally tuned by rtg, the creator of WOF, through extensive in-game testing.\n\n"
    "Includes movement, procedural body motion, sliding, camera composition and gunplay feedback.\n\n"
    "Recommended if you are unsure which settings to use.")
SHARE_FIELDS = ("iShareSlot8", "iShareCategory8", "iShareCommunity8", "iShareDelete8",
                "sShareTitle8", "sShareDescription8", "sShareAuthor8")


def stored_camera(key):
    """Store a camera-only snapshot in MCM. Never copy transient commands."""
    if key[1:5] != "Cam7" or key == "iCam7Command":
        raise ValueError(key)
    return key[0] + "Store74" + key[5:]


# One-shot actions set both visible windows. The sliders remain authoritative.
BUFFER_PRESETS = ((0, "끄기", "Off"), (100, "빠른 반응", "Responsive"),
                  (150, "제작자 설정", "Author's Preset"), (200, "여유", "Relaxed"),
                  (300, "연장", "Extended"))


def defaults():
    config = configparser.ConfigParser(interpolation=None)
    config.optionxform = str
    with (KO / CONFIG / "settings.ini").open(encoding="ascii") as f:
        config.read_file(f)
    if config.sections() != ["WOF"]:
        raise ValueError("Expected one [WOF] section")
    return dict(config["WOF"])


def action(function):
    return {"type": "CallGlobalFunction", "script": SCRIPT, "function": function, "params": []}


def menu(language):
    if language not in ("ko", "en"):
        raise ValueError(language)
    ko = language == "ko"
    values = defaults()
    pages = []

    def tr(pair):
        return pair[0 if ko else 1]

    def page(kr, en):
        pages.append(dict(pageDisplayName=f"{len(pages)+1:02}. {tr((kr, en))}", content=[]))

    def add(typ, text, **fields):
        pages[-1]["content"].append(dict(type=typ, text=tr(text), **fields))

    def section(kr, en):
        add("section", (kr, en))

    def info(kr, en):
        add("text", (kr, en))

    def button(fn, title, help_text):
        add("button", title, action=action(fn), help=tr(help_text))

    def option(key, title, help_text, limits=None, choices=None, unit=""):
        attrs = {}
        opts = dict(sourceType="ModSetting" + TYPES[key[0]])
        title = tr(title)
        display = values[key]
        if key.startswith("s"):
            typ = "textinput"
            display = tr(("비어 있음", "empty"))
        elif choices:
            typ = "dropdown"
            opts["options"] = tr(choices)
            display = opts["options"][int(display)]
        elif limits:
            typ = "slider"
            opts.update(zip(("min", "max", "step"), limits))
            if unit:
                display += " " + unit
                title += " (" + unit + ")"
            if key in USER_SPEED_KEYS:
                attrs["action"] = action("SelectCustom")
            if key == "iCam7Custom":
                attrs["action"] = action("CustomCamera7")
            if key == "fBodyStrength":
                attrs["action"] = action("SelectBodyCustom")
        else:
            typ = "switcher"
            display = tr(("켜짐", "On")) if display == "1" else tr(("꺼짐", "Off"))
            if key == "bMotionEmergency":
                attrs["action"] = action("ClearBoneRequests")
        if key in SLIDE_CUSTOM_KEYS:
            attrs["action"] = action("SelectSlideCustom")
        if key in ("bLabCycle","bLabIndependent"):
            attrs["action"] = action(key[1:])
        if key == "iLabGlobal":
            attrs["action"] = action("LabChanged")
        if key == "iBodyMode63":
            attrs["action"] = action("SelectMotion")
        if key == "iCam7Look74":
            attrs["action"] = action("SelectLook8")
        if key == "iShareSlot8":
            attrs["action"] = action("ClearDelete8")
        suffix = ("기본값 " if ko else "Default ") + display + "."
        if limits:
            suffix += f" [{limits[0]:g}-{limits[1]:g}]"
        add(typ, (title, title), id=key + ":WOF", valueOptions=opts, help=tr(help_text) + " " + suffix, **attrs)

    def share(name, title, hint):
        button(name + ("KO" if ko else "EN"), title, hint)

    page("프리셋 및 기본 설정", "Presets and general")
    section(f"WOF {RELEASE} · rtg", f"WOF {RELEASE} · rtg")
    share("Author", ("제작자 설정", "Author's Preset"), AUTHOR)
    share("Status", ("현재 설정 확인", "Current preset status"),
          ("현재 메뉴 설정이 제작자 설정과 일치하는지 확인합니다.",
           "Check whether the current menu values match the author's preset."))
    share("Undo", ("적용 전 설정 복원", "Restore previous settings"),
          ("직전 프리셋을 적용하기 전에 사용한 설정을 복원합니다.",
           "Restore your gameplay settings from just before the last preset change."))
    info("설정 변경 후 메뉴를 닫으면 적용됩니다. 게임을 다시 시작할 필요가 없습니다.",
         "Close the menu to apply settings. No game restart is required.")
    section("프리셋 관리", "Manage presets")
    option("iShareSlot8", ("사용자 슬롯", "User slot"),
           ("저장하거나 불러올 번호를 고릅니다. 번호만 바꾸면 현재 설정이 유지됩니다.",
            "Select a save or load slot. Choosing a number alone keeps your current settings."), (1,10,1))
    share("List", ("저장 목록 새로고침", "Refresh user list"),
          ("저장한 프리셋 이름과 빈 슬롯을 확인합니다.",
           "Show saved names and available slots."))
    share("Save", ("현재 설정 저장", "Save current settings"),
          ("선택한 슬롯의 기존 내용을 교체합니다. 아래에서 이름을 지정할 수 있습니다.",
           "Replace the selected slot with current settings. Optional name fields are below."))
    option("iShareCategory8", ("적용할 항목", "Apply scope"),
           ("아래 미리보기와 불러오기에만 적용합니다. 맨 위 제작자 설정은 전체를 적용합니다.",
            "Limit previews and loads below. The top Author's Preset button always applies all."),
           choices=(["전체","이동","이동 관성","슬라이딩","신체 관성","카메라 구도","카메라 연출","사격","조준","무기"],
                    ["All","Movement","Movement inertia","Sliding","Body motion","Framing","Camera motion",
                     "Gunplay","ADS","Weapons"]))
    share("PreviewUser", ("사용자 설정 미리보기", "Preview user preset"),
          ("현재 값과 차이를 확인합니다. 설정은 바뀌지 않습니다.",
           "Compare the selected slot with current settings without applying changes."))
    share("Load", ("사용자 설정 불러오기", "Load user preset"),
          ("선택한 슬롯에서 적용할 항목만 불러옵니다. 단축키와 진단 설정은 유지합니다.",
           "Load the chosen scope from this slot. Keep hotkeys and diagnostics."))
    share("PreviewAuthor", ("제작자 설정 미리보기", "Preview author's preset"),
          ("선택한 항목에서 현재 설정과 제작자 설정의 차이를 확인합니다.",
           "Check which settings the author's preset would change for this scope."))
    share("Part", ("제작자 설정 선택 적용", "Load author's preset by scope"),
          ("선택한 항목만 제작자 설정으로 바꿉니다. 다른 항목은 유지합니다.",
           "Apply the author's settings to the chosen scope only."))
    section("프리셋 공유", "Share presets")
    info("아래 입력란은 선택 사항입니다. 이름과 설명은 공유 파일에도 표시됩니다.",
         "All three fields are optional. Exported presets include this information.")
    info("줄바꿈과 /, \\, :, <, > 문자는 사용할 수 없습니다.",
         "Use one line without /, \\, :, < or >.")
    option("sShareTitle8", ("이름", "Preset name"),
           ("저장 또는 내보낼 이름입니다. 한글 32자, 영문 96자 이내로 입력하세요.",
            "Name for saving or exporting. Limit 96 UTF-8 bytes."))
    option("sShareDescription8", ("설명", "Description"),
           ("어떤 플레이에 맞춘 설정인지 적으세요. 한글 106자, 영문 320자 이내입니다.",
            "Describe the play style. Limit 320 UTF-8 bytes."))
    option("sShareAuthor8", ("작성자", "Author"),
           ("공개할 별명을 입력하세요. 개인 정보는 적지 마세요. 최대 96바이트입니다.",
            "Use a public alias only. Avoid personal information. Limit 96 UTF-8 bytes."))
    share("Export", ("현재 설정 내보내기", "Export current settings"),
          ("공유용 JSON을 로컬에 저장합니다. 게임 밖으로 전송하지 않습니다.",
           "Save a local JSON preset for sharing. No file is uploaded."))
    share("Community", ("커뮤니티 목록 새로고침", "Refresh community list"),
          ("설치한 커뮤니티 파일의 목록과 번호를 확인한 후 번호를 고르세요.",
           "Review the installed community files before choosing an index below."))
    option("iShareCommunity8", ("커뮤니티 번호", "Community index"),
           ("커뮤니티 목록에서 확인한 번호를 선택하세요.",
            "Choose the number shown in the latest community list."), (1,10,1))
    share("PreviewCommunity", ("커뮤니티 설정 미리보기", "Preview community preset"),
          ("적용 전 파일의 내용과 변경 범위를 확인합니다.",
           "Check the selected community preset and scope without changing settings."))
    share("Import", ("커뮤니티 설정 적용", "Apply community preset"),
          ("번호에 해당하는 파일을 검증하고 위에서 선택한 항목만 적용합니다.",
           "Validate the selected file and apply only the chosen scope."))
    section("슬롯 관리 및 복원", "Slots and recovery")
    share("Duplicate", ("사용자 슬롯 복제", "Duplicate user slot"),
          ("선택한 슬롯을 첫 번째 빈 슬롯으로 복사합니다.",
           "Copy the selected slot to the first available slot."))
    option("iShareDelete8", ("삭제할 슬롯 번호 확인", "Confirm slot to delete"),
           ("선택한 사용자 슬롯과 같은 번호를 입력한 후 삭제를 누르세요. 0은 취소입니다.",
            "Match the selected user slot, then press Delete. Set to 0 to cancel."), (0,10,1))
    share("Delete", ("선택한 사용자 슬롯 삭제", "Delete selected user slot"),
          ("두 번호가 일치하면 해당 슬롯을 삭제합니다. 현재 플레이 설정은 유지됩니다.",
           "Delete the slot only if both numbers match. Current gameplay values stay unchanged."))
    share("Original", ("이전 기본값 불러오기", "Load original defaults"),
          ("공유 대상인 플레이 설정을 제작자 조정 이전의 기본값으로 되돌립니다.",
           "Restore original gameplay defaults from before the author's tuning."))
    section("기본 설정", "General")
    option("bEnabled", ("WOF 사용", "Enable WOF"),
           ("끄면 진행 중인 WOF 자세를 정리하고 게임에 이동 제어를 돌려줍니다.",
            "Turn off to end WOF poses and return movement to the game."))
    option("iSprintControl", ("질주 제어 방식", "Sprint control"),
           ("전방도 가상 질주로 시험합니다. 모션 손실 시 LegacyForward로 되돌리세요.",
            "Test virtual forward sprint. Use LegacyForward if a pose is missing."),
           choices=(["LegacyForward","UnifiedGraph"],["LegacyForward","UnifiedGraph"]))
    option("iPreset", ("이동 속도 프리셋", "Movement preset"),
           ("기본 이동, 가벼운 전투, 빠른 전투 또는 직접 저장한 속도를 선택합니다.",
            "Keep game speeds, use a lighter or faster profile, or recall your saved speeds."),
           choices=(["바닐라", "라이트 콜옵", "풀 콜옵", "사용자 지정"],
                    ["Vanilla", "Light COD", "Full COD", "Custom"]))
    option("bSpeed", ("이동 속도 제어", "Speed control"),
           ("FullWOFForward에서 상태별 속도를 적용합니다. 끄면 기존 이동 방식을 따릅니다.",
            "Use speed targets in FullWOFForward. Turn off for the previous model."))
    option("bOmni", ("8방향 질주", "Eight-way sprint"),
           ("전방 외 방향에서도 질주할 수 있습니다.", "Allow sprinting outside the forward direction."))
    option("bAnimation", ("질주 애니메이션", "Sprint animations"),
           ("사용 중인 무기의 질주 자세를 요청합니다. 관찰 전용 모드에서는 적용되지 않습니다.",
            "Request weapon sprint poses. ObserveOnly mode keeps these off."))
    option("bInertia", ("이동 관성", "Movement inertia"),
           ("WOF 가감속과 방향 전환 효과를 적용합니다. 05에서 조절하세요.",
            "Use WOF speed ramps and turn effects. Tune them on page 05."))
    section("설정 적용", "Apply settings")
    info("메뉴를 닫으면 안전한 시점에 변경 사항이 적용됩니다.",
         "Close the menu to apply changes at the next safe update.")
    button("Reload", ("설정 다시 불러오기", "Reload settings"),
           ("WOF가 INI와 저장된 MCM 설정을 다시 읽습니다.",
            "Ask WOF to read the INI and saved MCM overrides again."))
    button("ResetAll", ("모든 페이지 초기화", "Reset all pages"),
           ("사용자 지정 속도를 포함해 모든 WOF 메뉴 값을 초기화합니다.",
            "Restore all WOF menu defaults, including your saved custom speeds."))

    page("이동 속도", "Movement speed")
    section("사용자 지정 · 게임 1초당 이동 단위", "Custom · Units per game second")
    info("값을 바꾸면 사용자 지정으로 전환합니다. 다른 프리셋을 선택해도 이 값은 남습니다.",
         "Editing a speed selects Custom. Your saved values stay here across presets.")
    info("걷기, 달리기, 질주, 전술 질주 순으로 더 높게 설정하세요.",
         "Keep Walk below Run, Run below Sprint and Sprint below Tactical sprint.")
    for key, title, help_text, low, high in (
        ("iWalk", ("걷기", "Walk"), ("걷기 모드에서 적용합니다.", "Used in walk mode."), 50, 250),
        ("iCrouch", ("웅크리기", "Crouch"), ("앉아서 이동할 때 적용합니다.", "Used while crouching."), 50, 300),
        ("iADS", ("조준 이동", "Aim down sights"), ("견착 조준 중에는 질주가 중단됩니다.", "Aiming ends sprint."), 50, 350),
        ("iRun", ("일반 달리기", "Run"), ("걷기보다 높고 질주보다 낮게 설정하세요.", "Keep above Walk and below Sprint."), 150, 500),
        ("iSprint", ("일반 질주", "Sprint"), ("일반 달리기보다 높게 설정하세요.", "Keep above Run."), 300, 750),
        ("iTactical", ("전술 질주", "Tactical sprint"), ("질주보다 높게 설정하고 04에서 켜세요.", "Keep above Sprint and enable on page 04."), 350, 850),
    ):
        option(key, title, help_text, (low, high, 5), unit="u/s")
    section("프리셋별 목표 속도", "Preset targets")
    info("위 순서대로 라이트 콜옵은 110 / 140 / 175 / 290 / 470 / 560입니다.",
         "Light COD in slider order    110 / 140 / 175 / 290 / 470 / 560")
    info("풀 콜옵은 120 / 160 / 205 / 350 / 525 / 635입니다.",
         "Full COD in slider order    120 / 160 / 205 / 350 / 525 / 635")
    info("바닐라는 일반 이동 시 기존 게임 속도를 유지합니다.",
         "Vanilla keeps the game's ordinary movement speeds.")

    page("방향별 이동", "Directional movement")
    option("iDirectionMode", ("배율 적용 방식", "Multiplier mode"),
           ("대칭은 오른쪽 값을 왼쪽에도 적용합니다. 동일은 전방 값을 모든 방향에 적용합니다.",
            "Mirror uses right values on the left. Uniform uses Forward for all directions."),
           choices=(["개별", "좌우 대칭", "전체 동일"], ["Independent", "Mirror right", "Uniform"]))
    section("달리기와 질주 배율", "Run and sprint scaling")
    option("iRearMode", ("방향별 속도", "Gait profile"),
           ("각 이동 속도에 한 번만 적용합니다. 걷기와 조준 속도는 유지합니다.",
            "Choose one multiplier set for running and sprinting. Walk and ADS keep their settings."),
           choices=(["기존 8방향","이동별 조절","전체 100%"],["Legacy 8-way","Per gait","Omni Equal 100%"]))
    for name,kr,en in (("Run","달리기","Run"),("Sprint","질주","Sprint"),("Tactical","전술 질주","Tactical")):
        for suffix,axis,side in (("","후방","rear"),("Diagonal","후방 대각선","rear diagonal")):
            option("fRear"+name+suffix,(kr+" "+axis,en+" "+side),
                   ("이동별 조절에서 기본 속도에 곱할 배율입니다.","Per-gait multiplier relative to base speed."),(.5,1.2,.05),unit="x")
    option("fSideGait", ("측면 공통 배율","Side multiplier"),
           ("달리기와 질주에 공통 적용합니다.","Per-gait side speed for all three gaits."),(.5,1.2,.05),unit="x")
    option("bSmoothRear", ("방향 사이 부드럽게 연결","Blend between directions"),
           ("이동 각도에 따라 배율을 연속적으로 계산합니다.","Use continuous angles in the per-gait profile."))
    section("기존 8방향 배율", "Legacy direction multipliers")
    for direction, kr, en in (
        ("Forward", "전방", "Forward"),
        ("ForwardLeft", "좌전방", "Forward left"),
        ("ForwardRight", "우전방", "Forward right"),
        ("Left", "좌측", "Left"),
        ("Right", "우측", "Right"),
        ("BackwardLeft", "좌후방", "Back left"),
        ("BackwardRight", "우후방", "Back right"),
        ("Backward", "후방", "Backward"),
    ):
        option("f" + direction, (kr, en),
               (kr + " 이동 배율입니다. 1.00은 프리셋 속도를 유지합니다.",
                "Scale " + en.lower() + " speed. Use 1.00 for the preset speed."),
               (0.50, 1.20, 0.05), unit="x")

    page("질주와 전술 질주", "Sprint & tactical sprint")
    section("전술 질주", "Tactical sprint")
    info("FullWOFForward 모드에서 01의 이동 속도 제어를 켜세요.",
         "Tactical sprint needs FullWOFForward and Speed control on page 01.")
    info("첫 입력으로 바로 질주합니다. 지속 시간과 AP는 07에서 조절하세요.",
         "The first press starts normal sprint. Tune duration and AP on page 07.")
    option("bTactical", ("전술 질주 사용", "Enable tactical sprint"),
           ("기존 질주 자세를 유지하며 잠시 속도를 높입니다.",
            "Use a short speed boost with the existing sprint pose."))
    option("iActivation", ("발동 방식", "Activation"),
           ("질주를 두 번 누르거나 질주 중 추가 키를 누릅니다.",
            "Tap Sprint twice or press a second key while sprinting."),
           choices=(["질주 두 번", "별도 키"], ["Double tap", "Extra key"]))
    option("iDoubleTapMs", ("두 번 누르기 간격", "Double tap window"),
           ("실제 경과 시간 기준입니다. 누른 채 유지하면 두 번으로 세지 않습니다.",
            "Real time between two presses. Holding a key counts once."),
           (100, 600, 25), unit="ms")
    option("iHotkey", ("별도 키 코드", "Extra key code"),
           ("Windows 가상 키 코드입니다. 0은 미지정, 86은 V입니다. 키 중복을 확인하세요.",
            "Windows virtual key. 0 clears the binding, 86 uses V. Check for conflicts."),
           (0, 254, 1), unit="VK")

    page("관성", "Inertia")
    section("가속과 감속", "Acceleration and braking")
    info("관성은 01에서 켭니다. 게임의 기본 충돌과 감속은 그대로 유지됩니다.",
         "Enable inertia on page 01. Game collision and damping still apply.")
    option("iAccelerationMs", ("질주 진입", "Sprint entry"),
           ("질주 속도까지 WOF가 가속하는 시간입니다.", "WOF ramp to sprint speed."),
           (0, 750, 10), unit="ms")
    option("iDecelerationMs", ("질주 해제", "Sprint release"),
           ("계속 이동하면서 질주만 해제했을 때 감속하는 시간입니다.",
            "Ramp down when you release Sprint but keep moving."),
           (0, 750, 10), unit="ms")
    section("방향 전환 시 속도 유지율", "Speed retained on turns")
    for angle in (45, 90, 135, 180):
        option("fRetention" + str(angle), (f"{angle}도 전환", f"{angle}° turn"),
               ("방향을 바꿀 때 유지할 비율입니다. 0.90은 90%를 유지합니다.",
                "Fraction retained through this turn. 0.90 keeps 90%."),
               (0.50, 1.00, 0.01), unit="x")
    option("fTurnStrength", ("전환 감속 강도", "Turn braking"),
           ("0은 감속을 없애고 1은 위 유지율을 그대로 적용합니다.",
            "0 removes turn braking. 1 applies the selected retention."),
           (0.00, 1.00, 0.05), unit="x")
    section("전술 질주 전환", "Tactical transitions")
    option("iTacticalInMs", ("전술 질주 진입", "Tactical entry"),
           ("일반 질주에서 전술 질주로 가속하는 시간입니다.", "Ramp from normal to tactical sprint."),
           (0, 750, 10), unit="ms")
    option("iTacticalOutMs", ("일반 질주 복귀", "Tactical exit"),
           ("전술 질주가 끝난 뒤 일반 질주 속도로 돌아오는 시간입니다.",
            "Ramp back to normal sprint at the end of a boost."),
           (0, 750, 10), unit="ms")

    page("애니메이션", "Animation")
    section("방향별 질주 자세", "Sprint pose by direction")
    info("01에서 질주 애니메이션을 켜세요. 방향별 자세를 꺼도 이동은 유지됩니다.",
         "Enable animations on page 01. Disabling a pose leaves movement available.")
    for key, kr, en in (
        ("Forward", "전방", "Forward"),
        ("FrontDiagonal", "전방 대각선", "Front diagonals"),
        ("Side", "측면", "Sides"),
        ("RearDiagonal", "후방 대각선", "Rear diagonals"),
        ("Backward", "후방", "Backward"),
    ):
        option("bPose" + key, (kr, en),
               ("게임의 전방 질주 자세를 요청합니다.", "Request the game's forward sprint pose.")
               if key == "Forward" else
               ("해당 방향의 하체 이동에 질주 상체 자세를 더합니다. 호환 그래프가 필요합니다.",
                "Add the sprint pose above directional footwork. Requires a compatible graph."))
    section("상체와 전환", "Upper body and transitions")
    option("bParentYaw", ("상체 방향 보정", "Upper body alignment"),
           ("지원되는 자세에서 하체 회전이 상체로 전달되는 양을 줄입니다.",
            "Reduce rotation passed from the lower body in supported poses."))
    option("fPoseStrength", ("보정 강도", "Correction strength"),
           ("0은 보정 없음, 1은 전체 보정입니다.", "0 removes the correction. 1 uses full strength."),
           (0., 1., 0.05), unit="x")
    option("iPoseSmoothingMs", ("상체 전환 시간", "Alignment smoothing"),
           ("0과 100에서는 추가 보간을 끕니다. 기존 애니메이션의 보간은 유지됩니다.",
            "0 and 100 skip extra smoothing. Animation blending stays active."),
           (0, 200, 5), unit="ms")
    option("iForwardHandoffMs", ("전방 경유 허용 시간", "Forward bridge"),
           ("대각선 사이에 잠깐 전방을 거칠 때 자세를 유지합니다. 입력 해제는 즉시 처리합니다.",
            "Keep the pose on short passes through Forward. Release still takes priority."),
           (0, 100, 5), unit="ms")

    page("AP와 지구력", "AP & stamina")
    section("질주 비용", "Sprint cost")
    info("WOF가 담당하는 구간에만 배율을 적용합니다. 무료 질주 효과는 유지됩니다.",
         "Multipliers apply only to WOF charges. Free sprint effects stay free.")
    info("게임에서 직접 차감하는 전방 질주 비용은 그대로입니다.",
         "The engine still sets the cost when it owns forward sprint.")
    option("bAP", ("WOF AP 소모", "WOF AP drain"),
           ("WOF가 담당하는 질주 구간의 AP 비용을 적용합니다.",
            "Charge AP during WOF-controlled sprint intervals."))
    option("fNormalAP", ("일반 질주 비용", "Normal sprint cost"),
           ("기본 질주 비용에 곱합니다.", "Scale the underlying sprint cost."),
           (0.25, 2.0, 0.05), unit="x")
    option("fTacticalAP", ("전술 질주 비용", "Tactical sprint cost"),
           ("전술 질주 중 사용할 비용 배율입니다.", "Cost multiplier during a tactical sprint."),
           (1., 3., 0.05), unit="x")
    option("iExhaustion", ("AP 고갈 후 재진입", "After exhaustion"),
           ("질주 키를 놓고 다시 누르거나 AP 회복 후 복귀하도록 설정합니다.",
            "Release and press Sprint again, or allow a return after AP recovery."),
           choices=(["키 재입력", "회복 후 복귀"], ["Repress", "On recovery"]))
    section("전술 질주 시간", "Tactical timing")
    option("fDuration", ("최대 지속 시간", "Max duration"),
           ("게임 시간 기준입니다. AP가 무료여도 시간이 지나면 종료합니다.",
            "Game seconds. The boost expires even with free AP."),
           (0.5, 15., 0.5), unit="s")
    option("fCooldown", ("재사용 대기시간", "Cooldown"),
           ("전술 질주가 끝난 뒤 다시 사용할 때까지의 게임 시간입니다.",
            "Game seconds before you can trigger another tactical sprint."),
           (0., 30., 0.5), unit="s")

    page("호환성", "Compatibility")
    section("다른 동작과의 전환", "Movement and combat")
    option("bZK", ("ZK 슬라이딩 연동", "ZK slide integration"),
           ("지원되는 ZK 버전이 연결되면 WOF 전방 질주 자격을 전달합니다.",
            "Share forward sprint eligibility when a supported ZK version is linked."))
    option("bAutoResume", ("전투 후 질주 복귀", "Resume after combat"),
           ("전투 동작이 끝나고 이동과 질주 키를 계속 누르는 경우에만 복귀합니다.",
            "Resume when combat ends if you still hold movement and Sprint."))
    section("항상 적용되는 보호", "Built-in safeguards")
    info("1인칭에서는 개입하지 않습니다. 외부 이동과 게임의 이동 제한이 우선합니다.",
         "Third person only. External movement and game restrictions take priority.")
    info("MWB 질주 시야각 억제는 선택 설치 파일에서 관리합니다.",
         "The optional MWB file controls sprint FOV suppression.")
    info("시간 배율은 기존 게임 설정을 따릅니다.",
         "WOF respects the existing game time multiplier.")

    page("진단", "Diagnostics")
    section("기록", "Recording")
    for key, kr, en, hint_kr, hint_en in (
        ("bLog", "기본 로그", "Basic log", "WOF 실행 상태와 주요 사건을 기록합니다.",
         "Record WOF status and key events."),
        ("bCSV", "이동 CSV", "Movement CSV", "이동 상태와 실제 좌표를 표로 저장합니다.",
         "Save movement states and coordinates for analysis."),
        ("bTransitions", "고해상도 전환 CSV", "High-resolution CSV", "이동 CSV와 함께 켜면 전환 전후를 자세히 기록합니다.",
         "Enable with Movement CSV to capture transitions in detail."),
    ):
        option(key, (kr, en), (hint_kr, hint_en))
    section("세부 진단", "Detailed traces")
    for key, kr, en, hint_kr, hint_en in (
        ("bAnimationTrace", "애니메이션", "Animation", "자세 진입과 종료 검사 결과를 기록합니다.",
         "Trace pose entry and exit checks."),
        ("bSpeedTrace", "속도", "Speed", "속도 입력과 출력, 감쇠 판정 근거를 기록합니다.",
         "Trace speed requests, results and damping checks."),
        ("bAPTrace", "AP 비용", "AP cost", "지구력과 무료 질주 판정 근거를 기록합니다.",
         "Trace Endurance and free sprint calculations."),
        ("bZKTrace", "ZK 연동", "ZK integration", "슬라이딩 자격 전달 상태를 기록합니다.",
         "Trace sprint eligibility for ZK slides."),
    ):
        option(key, (kr, en), (hint_kr, hint_en))
    info("실제 적용값은 F4SE 폴더의 WOF 세션 로그에서 확인하세요.",
         "Check the WOF session log under F4SE for applied settings.")

    page("슬라이딩", "Sliding")
    info("WOF 슬라이딩은 C, ZK는 웅크리기입니다. 키가 겹치면 아래에서 바꾸세요.",
         "WOF uses C. ZK uses crouch. Change the WOF key below if they overlap.")
    info("ZK 1.4.0 필요. 하체 실험에는 로컬 그래프와 MWB 교체 규칙도 필요합니다.",
         "Requires ZK 1.4.0. Lower modes need local graphs and the MWB rule.")
    info("지상에서 질주하며 슬라이딩 키를 누르세요. 추진이 시작되면 이동키를 놓아도 됩니다.",
         "Tap the slide key while sprinting on land. You can let go once propulsion starts.")
    info("끊김 후 질주와 C를 놓고 평지에서 이동하면 하체를 다시 확인합니다.",
         "After a hitch, release sprint and C. Move on level ground for a recheck.")
    info("제어 모드에서 몸이 내려가지 않으면 다음 전방 입력은 전신 모션만 시험합니다.",
         "No low pose in controlled mode? Next forward press tests full-body only.")
    option("bSlides", ("슬라이딩 연동", "Slide integration"),
           ('WOF 연동만 끕니다. ZK 원본은 그대로 작동합니다.', 'Controls WOF integration only. ZK remains independent.'))
    option("iSlideMode", ("작동 모드", "Slide mode"),
           ('진단은 전신, 하체는 이동 없는 시험, WOF 제어는 하체와 추진을 함께 씁니다.', 'Diagnostic plays full body. Controlled adds propulsion to a lower body pose.'), choices=(["끄기","ZK 기본","전신 진단","하체 시험","WOF 제어"],["Off","Native ZK","Diagnostic","Lower body","WOF controlled"]))
    option("iSlideKey", ("슬라이딩 키 VK", "Slide key VK"),
           ('0은 미지정, 67은 C입니다. 웅크리기와 다른 키를 쓰세요.', '0 unbound, 67 C. Do not share the crouch key.'), (0,254,1))
    option("bSlideTicket", ("비전방 ZK 자격 실험", "ZK extra directions"),
           ('ZK에 질주 자격만 전달합니다. 이동 방향은 ZK가 정합니다.', 'Offers sprint eligibility only. ZK chooses direction.'))
    option("bSlideOmni", ("하체 8방향", "8-way lower layer"),
           ('끄면 전방만 허용합니다. 전신 진단은 항상 전방만 지원합니다.', 'Off limits attempts to forward. Full-body probes are forward only.'))
    option("fSlideMinimum", ("최소 질주 시간", "Minimum sprint"),
           ('직전 실제 질주가 필요합니다. 같은 틱 입력은 제외됩니다.', 'Requires a preceding sprint receipt. Same-tick starts are excluded.'), (0,1,.05), unit="s")
    option("bSlideLog", ("슬라이드 로그", "Slide logging"),
           ('시작과 종료 사유를 기본 로그와 CSV에 기록합니다.', 'Record attempts and exits in the main log and CSV.'))
    option("bSlideHigh", ("고해상도 기록", "High resolution CSV"),
           ('상세 CSV를 켠 경우 활주 구간 전체를 보존합니다.', 'Keep continuous slide samples when transition CSV is enabled.'))
    section("슬라이딩 스타일", "Slide style")
    option("iSlidePreset", ("슬라이딩 프리셋", "Slide preset"),
           ("이동 프리셋과 독립적입니다. 아래 시간, 거리, 감속을 바꾸면 사용자 지정으로 전환됩니다.",
            "Independent of run speed. Editing distance, timing or braking selects Custom."),
           choices=(["사실적", "아케이드", "풀 콜옵", "영화풍", "사용자 지정"],
                    ["Realistic", "Arcade", "Full COD", "Cinematic", "Custom"]))
    info("일반/전술(m)  사실적 3.5 / 4.5, 아케이드 5 / 6.5, 풀 콜옵 7.5 / 9, 영화풍 10 / 12",
         "Normal/tactical (m)  Realistic 3.5 / 4.5, Arcade 5 / 6.5, Full 7.5 / 9, Film 10 / 12")
    info("아래 시간·거리·감속은 사용자 지정 보관값입니다. 변경은 다음 활주부터 적용됩니다.",
         "Timing, distance and brake sliders store Custom values. Changes apply next slide.")
    option("bSlideAutoTime", ("거리로 시간 자동 계산", "Auto timing from distance"),
           ("속도와 감속 곡선으로 활주 시간을 정합니다. 안전 범위를 벗어나면 거리와 시간을 제한합니다.",
            "Fit time to speed and braking. Safe limits can shorten or lengthen the slide."))
    option("iSlideBrake", ("감속 강도", "Braking"),
           ("감속 시점을 바꿉니다. 자동 계산 시 전체 시간도 바뀝니다.",
            "Adjust braking onset. Auto timing also refits slide duration."), (50,200,5), unit="%")
    option("iSlideAPScale", ("슬라이딩 AP 배율", "Slide AP scale"),
           ("WOF가 소모하는 일반 및 전술 활주 AP에만 적용됩니다.",
            "Scale WOF slide costs only. Both normal and tactical slides use this value."), (0,300,5), unit="%")
    option("bSlideScaleSprint", ("질주 속도 반영", "Scale by sprint speed"),
           ("일반 활주 시 질주 속도와 프리셋 영향 값을 사용합니다.",
            "Use the normal sprint speed and the inheritance slider for normal slides."))
    option("bSlideScaleTactical", ("전술 질주 속도 반영", "Scale by tactical speed"),
           ("전술 활주 시 전술 질주 속도와 프리셋 영향 값을 사용합니다.",
            "Use tactical sprint speed and the inheritance slider for tactical slides."))
    option("iSlideSteering", ("슬라이딩 방향", "Slide steering"),
           ("고정은 진입한 월드 방향을 유지합니다. 시선은 자유롭게 돌릴 수 있습니다.",
            "Locked preserves entry heading in world space. Look around freely."),
           choices=(["고정","제한 조향","자유 조향"],["Locked","Limited steering","Free steering"]))
    button("ReadStatus", ("예상 거리와 시간 확인", "Check distance and time"),
           ("메뉴 종료 후 실제 설정으로 계산된 예상값과 제한 여부를 확인합니다.",
            "Close the menu for the DLL estimate. Terrain and actual launch speed still matter."))
    section("하체 동작 시간", "Lower-body timing")
    info("전체 시간은 진입, 일반 또는 전술 활주, 복귀 시간을 더한 값입니다.",
         "Total time is entry plus normal or tactical glide plus recovery.")
    option("bSlidePoseSmoothing", ("부드러운 진입", "Smooth slide entry"),
           ("설정한 진입 곡선에 따라 하체를 점진적으로 낮춥니다.",
            "Lower the body gradually using the selected entry curve."))
    option("iSlideEntryBlendMs", ("진입 시간", "Entry time"),
           ("예비 동작을 포함한 게임 시간입니다. 키 입력은 즉시 처리합니다.",
            "Game time including anticipation. Input still responds immediately."), (100,500,5), unit="ms")
    option("iSlideAnticipationMs", ("예비 동작 시간", "Anticipation"),
           ("몸을 낮추기 시작하는 구간입니다. 전체 진입 시간의 절반까지 적용합니다.",
            "Time spent easing down, capped at half the total entry time."), (0,100,5), unit="ms")
    option("iSlideEntryCurve", ("진입 보간 곡선", "Entry curve"),
           ("스무더스텝 선택 시 기본으로 관성 감쇠를 대신 사용합니다. INI에서 끌 수 있습니다.",
            "SmootherStep uses inertial easing instead when SlideInertialization is on (default)."),
           choices=(["선형", "스무스스텝", "스무더스텝"], ["Linear", "SmoothStep", "SmootherStep"]))
    option("iSlideGlideMs", ("일반 활주 시간", "Normal glide"),
           ("일반 질주에서 진입한 뒤 낮은 자세로 미끄러지는 구간입니다.",
            "Time spent gliding between entry and recovery after a normal sprint."), (200,2000,5), unit="ms")
    option("iTacSlideGlideMs", ("전술 활주 시간", "Tactical glide"),
           ("전술 질주 연계 시 일반 활주 시간을 대신합니다.",
            "Replaces the normal glide time when using the tactical profile."), (200,2500,5), unit="ms")
    option("iSlideExitBlendMs", ("복귀 시간", "Recovery time"),
           ("일반 및 전술 활주에서 다음 자세로 전환하는 시간입니다.",
            "Time to transition out of the low pose after either glide."), (100,500,5), unit="ms")
    section("하체 경로 전용", "Lower layer only")
    option("bSlideHip", ("지향사격 시 활주", "Continue on hip fire"),
           ('발사 입력을 막지 않고 활주를 유지합니다. 발사는 게임이 처리합니다.', 'Keep sliding on fire input. The game handles actual shots.'))
    option("bSlideADS", ("조준 시 활주", "Continue on ADS"),
           ('조준을 강제하지 않습니다. 기존 조준 입력을 유지합니다.', 'Keep sliding while aiming. Never force weapon state.'))
    option("bSlideReload", ("재장전 시 종료", "End on reload"),
           ('켜면 재장전을 시작할 때 활주를 끝냅니다. 재장전 입력은 항상 우선합니다.',
            'End the slide when a reload begins. Reload input always takes priority.'))
    option("bSlideCancel", ("캔슬 허용", "Allow cancel"),
           ('개인 하체 레이어만 해제합니다. 전신 모션은 자연 종료합니다.', 'Only the private layer can be cancelled. Full-body idles expire naturally.'))
    option("fSlideCancelTime", ("캔슬 최소 시간", "Earliest cancel"),
           ('두 번째 입력 캔슬을 허용할 게임 시간입니다.', 'Earliest allowed second press in game seconds.'), (0,.8,.05), unit="s")
    option("bSlideJump", ("점프 시 종료", "Cancel on jump"),
           ('점프 입력은 그대로 전달합니다. 공중에서는 항상 추진을 멈춥니다.', 'Pass jump through. Airborne motion always stops propulsion.'))
    option("bSlideAgain", ("같은 키로 종료", "Cancel on second press"),
           ('지정 키를 다시 눌러 활주를 종료합니다.', 'End the private slide with a second key press.'))
    option("bSlideResume", ("질주 자동 복귀", "Resume sprint"),
           ('끄면 질주 키를 다시 누를 때까지 일반 이동합니다.', 'If off, release sprint before the next sprint.'))
    section("WOF 이동 실험", "WOF physics trial")
    option("fSlideInitial", ("초기 속도", "Initial speed"),
           ('풀 콜옵 기준입니다. 한계는 초당 900유닛입니다.', 'Full COD reference. Maximum 900 units per second.'), (300,850,5), unit="u/s")
    option("fSlideInherit", ("프리셋 영향", "Sprint inheritance"),
           ('1은 질주 목표 비율, 0은 고정 초기 속도입니다.', '1 scales with the sprint preset. 0 uses fixed speed.'), (0,1,.05))
    option("fSlideTargetMeters", ("일반 목표 거리", "Normal target distance"),
           ("속도와 시간에 맞춰 가능한 거리로 제한합니다. 막힌 거리는 보충하지 않습니다.",
            "Speed and time limit the reachable distance. Obstacles can shorten it."), (2,15,.1), unit="m")
    option("fSlideCooldown", ("재사용 대기", "Cooldown"),
           ('캔슬 이후에도 유지되는 게임 시간입니다.', 'Game time lockout also applies after a cancel.'), (.2,3,.1), unit="s")
    option("fSlideEnd", ("종료 속도", "End speed"),
           ('추진을 일찍 끝낼 속도입니다. 0은 끝까지 유지합니다.', 'Stop propulsion early below this speed. Zero keeps the full curve.'), (0,200,5), unit="u/s")
    option("fSlideLimit", ("최대 조향각", "Steering limit"),
           ('최초 진행 방향 기준 최대 각도입니다.', 'Maximum angle relative to entry direction.'), (0,15,1), unit="deg")
    option("fSlideStrength", ("조향 강도", "Steering strength"),
           ('조향 반응 속도입니다. 추진력을 추가하지 않습니다.', 'Steering response without additional thrust.'), (0,1,.05))
    section("전술 및 비용", "Tactical and AP")
    option("bSlideTactical", ("전술 질주 연계", "Tactical profile"),
           ('전술 질주 중 전용 곡선을 선택합니다.', 'Use the tactical curve during tactical sprint.'))
    option("fTacSlideInitial", ("전술 초기 속도", "Tactical speed"),
           ('전술 질주에서 시작하는 초기 속도입니다.', 'Initial speed for tactical entries.'), (350,900,5), unit="u/s")
    option("fTacSlideTargetMeters", ("전술 목표 거리", "Tactical target distance"),
           ("전술 활주의 속도와 시간에 맞춰 가능한 거리로 제한합니다.",
            "Tactical speed and time limit the reachable distance."), (3,20,.1), unit="m")
    option("fTacSlideCooldown", ("전술 재사용 대기", "Tactical cooldown"),
           ('전술 활주 이후의 게임 시간입니다.', 'Game seconds after a tactical slide.'), (.2,3,.1), unit="s")
    option("bSlideAP", ("독립 AP 비용", "WOF slide cost"),
           ('제어 모드에서만 적용됩니다. 무료 질주와 별도입니다.', 'Controlled mode only. Independent of free sprint.'))
    option("fSlideCost", ("일반 비용", "Normal cost"),
           ('일반 활주 실제 추진 후 한 번 차감합니다.', 'Once after the first normal slide write.'), (0,80,1), unit="AP")
    option("fTacSlideCost", ("전술 비용", "Tactical cost"),
           ('전술 활주 실제 추진 후 한 번 차감합니다.', 'Once after the first tactical slide write.'), (0,80,1), unit="AP")
    section("WOF 슬라이딩 효과음", "WOF slide sound effects")
    info("WOF 전용 음량입니다. 게임과 ZK 기본 활주 음량은 바뀌지 않습니다.",
         "The WOF mixer leaves game volume and native ZK slides unchanged.")
    info("선택 파일 폴더   Data/Sound/FX/WOF/   ·   PCM 16비트 WAV",
         "Optional WAV folder   Data/Sound/FX/WOF/   ·   16-bit PCM")
    option("bSlideAudio", ("활주 효과음", "Slide sound effects"),
           ("설치된 ZK 1.4.0의 두 WAV가 있어야 WOF 효과음이 재생됩니다.",
            "WOF playback requires both original WAV files from the installed ZK 1.4.0."))
    option("fSlideMaster", ("전체 효과음 음량", "Master gain"),
           ("아래 효과음에 공통으로 곱하는 음량입니다. 0은 음소거입니다.",
            "Multiplies each gain below. Set to zero to mute WOF slides."), (0,1,.05))
    option("fSlideHit", ("진입 충격음", "Ground impact"),
           ("활주가 시작될 때 바닥에 닿는 소리입니다.",
            "Impact at the start of the slide."), (0,1,.05))
    option("fSlideMoving", ("지면 마찰음", "Ground friction"),
           ("바닥을 따라 미끄러지는 소리의 음량입니다.",
            "Adjust the sound of sliding across the ground."), (0,1,.05))
    option("fSlideGear", ("장비 소리", "Equipment"),
           ("직접 설치한 SlideEquipment.wav가 있을 때만 재생합니다.",
            "Plays only when you supply SlideEquipment.wav."), (0,1,.05))
    option("fSlideExit", ("종료 효과음", "Exit sound"),
           ("직접 설치한 SlideExit.wav가 있을 때만 재생합니다.",
            "Plays only when you supply SlideExit.wav."), (0,1,.05))
    option("bSlideAudioLog", ("효과음 진단 기록", "Sound diagnostics"),
           ("활주 효과음의 재생과 종료를 진단 기록에 남깁니다.",
            "Record slide sound starts and stops in diagnostics."))

    page("절차적 애니메이션", "Procedural Animation")
    section("3인칭 몸동작", "Third-person motion")
    info("몸동작 모드와 단계, 자동 시험은 13 실험실에서 선택합니다.",
         "Choose presets, stage and automatic tests on page 13.")
    extreme = [f"Extreme {i}%" + (" Uniform" if i == 500 else "") for i in range(250, 501, 50)]
    extreme += ["Extreme Dynamic", "Extreme Tactical"]
    option("iBodyMode63", ("몸동작 모드", "Motion mode"),
           ("시그니처는 430%입니다. 모드 변경 시 단일 시험을 끝냅니다.",
            "Signature applies 430%. Changing mode ends single-joint tests."),
           choices=(["끄기", "은은함", "균형", "영화풍", "사용자 지정", "쇼케이스 100%", "쇼케이스 150%", "쇼케이스 200%", *extreme, "WOF 시그니처 — 권장"],
                    ["Disabled", "Subtle", "Balanced", "Cinematic", "Custom", "Showcase 100%", "Showcase 150%", "Showcase 200%", *extreme, "WOF Signature"]))
    option("iCalibratedStage", ("적용 단계", "Joint stage"),
           ("A는 척추 1입니다. 다음 단계마다 표시한 관절이 추가됩니다. 지원되는 관절만 작동합니다.",
            "A uses Spine 1 X. B applies pelvis and spine XYZ on a verified graph."),
           choices=(["A 척추 1", "B +골반", "C +척추 2", "D +목", "E +양쪽 쇄골"],
                    ["A Spine 1", "B +Pelvis", "C +Spine 2", "D +Neck", "E +Clavicles"]))
    option("iJointSet", ("관절별 비교", "Joint comparison"),
           ("선택 단계가 지원하는 관절 한 곳만 구동할 수 있습니다.",
            "Isolate one joint supported by the active stage."),
           choices=(["선택 단계 전체"]+[j[1] for j in JOINTS],["Selected stage"]+[j[2] for j in JOINTS]))
    option("bBodyHUD", ("몸동작 상태 표시", "Motion HUD"),
           ("명령각과 후속 소비 채널 수를 표시합니다. 실제 관절 각도는 로그로 확인하세요.",
            "Shows requested angles and consumed channels. Use logs for measured rotations."))
    option("bMotionDetail", ("상세 연속 표본","Detailed frame groups"),
           ("평소 연속 표본 묶음과 실험 중 모든 평가를 기록합니다.",
            "Capture adjacent samples during play and every evaluation during tests."))
    section("시각 검증 및 단축키", "Visual Proof and shortcuts")
    option("iProofMode65", ("시험 종류", "Proof mode"),
           ("시험 키를 다시 누르면 취소합니다. 결과는 세션 로그에 기록됩니다.",
            "Press the proof key again to cancel. Results are saved in the session log."),
           choices=(["3단계 자동 비교","단일 축 ±","전체 18축 ±"],["Compare 100/150/200","Single axis +/-","Sweep all 18 axes +/-"]))
    option("iProofJoint65", ("단독 시험 관절", "Isolated joint"),
           ("시험 중 다른 관절 명령은 0입니다.", "Zeros all other channels in isolated mode."),
           choices=([j[1] for j in JOINTS],[j[2] for j in JOINTS]))
    option("iProofAxis65", ("단독 시험 축", "Isolated local axis"),
           ("대상 관절의 로컬 축입니다.", "Local joint axis."), choices=(list("XYZ"),list("XYZ")))
    option("iCountdown65", ("준비 시간", "Countdown"),
           ("이동키를 놓은 후 게임 시간 기준 초 단위입니다.", "Game seconds after movement stops."),(1,6,1))
    option("fProofTiming65", ("단계 시간 배율", "Step duration factor"),
           ("세 강도에 동일하게 적용합니다.", "Scales every trial duration equally."),(.5,2,.1))
    extra=["F8","F6","F2","F3","F4"]
    option("iCycleKey65", ("쇼케이스 강도 순환", "Cycle Showcase strength"),
           ("100%, 150%, 200% 순으로 전환합니다. 다른 단축키와 겹치지 않게 선택하세요.",
            "Cycles 100%, 150%, 200%. Avoid conflicting keys."),choices=(["끄기",*extra],["Off",*extra]))
    option("iEmergencyKey65", ("신체 관성 긴급 중단", "Stop body motion"),
           ("시험과 자세 보정을 중단합니다.", "Cancels the proof and mutes body motion."),
           choices=(["끄기",*extra],["Off",*extra]))
    option("bSlideStatus65", ("슬라이딩 복구 대시보드", "Slide recovery dashboard"),
           ("3인칭에서 준비 상태, 제어권 상실 이유와 시각, 복구와 입력 대기를 표시합니다.",
            "See readiness, owner, last loss, recovery and pending input in third person."))
    info("14번 질주 입력 표시와 이동 제어권 표시를 꺼야 이 패널이 보입니다.",
         "Turn off the sprint input and ownership HUDs on page 14 to see this panel.")
    info("상실 시각은 로그 기준 초, 복구와 입력 대기 잔여 시간은 ms입니다.",
         "Loss time uses log seconds. Recovery and remaining input time use ms.")
    button("StartDemo", ("시각 검증 시작 / 취소","Start / cancel Visual Proof"),
           ("E 단계에서 총을 꺼내고 정지하세요. 기울기, 비틀기와 어깨를 비교합니다. 이동 시 취소됩니다.",
            "Stand still in Stage E with a drawn weapon. Compare lean, twist and shoulders. Move to cancel."))
    keys=["F11","F2","F3","F4"]
    option("iBodyKey64", ("신체 관성 비교 키", "Body A/B key"),
           ("3인칭에서 신체 관성만 전환합니다. 다른 모드와 겹치면 변경하세요.",
            "Toggle only body motion in third person. Change if another mod uses this key."),
           choices=(["끄기",*keys],["Off",*keys]))
    proof_keys=["F10","F6","F7","F8"]
    option("iProofKey", ("시각 검증 시작·취소 키", "Visual Proof start / cancel"),
           ("총기 인출 후 정지하세요. F10은 다른 모드와 겹칠 수 있습니다.",
            "Stand still with a gun drawn. F10 may conflict with other mods."),
           choices=(["끄기",*proof_keys],["Off",*proof_keys]))
    option("fProofGain", ("시각 검증 강도", "Visual Proof strength"),
           ("정지 실험에만 적용합니다.", "Affects the standing test only."), (0.25,1,0.05))
    option("fStartGain", ("출발 기울기", "Launch lean"),
           ("출발과 가속 반응을 조절합니다.", "Scale the initial acceleration response."), (0,1.5,0.05))
    option("fStopGain", ("급정지 관성", "Braking inertia"),
           ("감속 후 남는 몸통 반응입니다.", "Adjust residual lean during braking."), (0,1.5,0.05))
    option("fSideGain", ("측면 반응", "Lateral response"),
           ("좌우 체중 이동을 조절합니다.", "Scale lateral weight transfer."), (0,1.5,0.05))
    option("fTurnGain", ("방향 전환 반응", "Turn response"),
           ("방향 전환에 따른 비틀림을 조절합니다.", "Adjust turn-induced twist."), (0,1.5,0.05))
    option("fCurveGain", ("원형 질주 기울기", "Cornering lean"),
           ("실제 경로가 휠 때 안쪽으로 기웁니다.", "Lean into turns based on actual movement."), (0,1.5,0.05))
    option("fPhaseGain", ("관절 반응 시간차", "Joint timing spread"),
           ("관절별 응답 차이를 조절합니다.", "Scale the differences in joint response times."), (0,1.5,0.05))
    option("fFireRetain", ("사격 시 잔여 강도", "Firing retention"),
           ("사격 보호 한도 안에서만 적용합니다.", "Retain motion within combat safety limits."), (0,0.25,0.01))
    option("fReloadRetain", ("재장전 시 잔여 강도", "Reload retention"),
           ("무기 자세 보호가 우선합니다.", "Weapon alignment guards take priority."), (0,0.25,0.01))
    option("fSlideBodyGain", ("슬라이딩 신체 반응", "Slide body gain"),
           ("하체 마스크 구간은 기존 모션을 유지합니다.", "Preserve the original masked animation."), (0,1,0.05))
    option("fTorsoLimit", ("합성 몸통 상한", "Torso limit"),
           ("100% 기준 합성 상한입니다. 검증된 실험 그래프에서 최대 두 배까지 조절됩니다.", "Base limit in degrees at 100%. Scales up to twice this on the experimental graph."), (1,5.45,0.05))
    option("bXYZCalibration", ("캐릭터 기준 XYZ 보정", "Actor-space XYZ calibration"),
           ("B 이상에서 관절 방향에 맞춰 회전축을 계산합니다. 끄면 이전 계산을 사용합니다.",
            "Map rotation to each joint in B or higher. Turn off to compare the older calculation."))
    button("ReadStatus", ("DLL 적용 상태 재조회", "Read back DLL status"),
           ("메뉴를 닫으면 단계, 관절, 채널 수, 수락 상태, 처리 시간과 차단 사유를 표시합니다.",
            "Close the menu to see stage, joints, channels, acceptance, cost and block reason."))
    button("ClearBoneRequests", ("원래 자세로 복귀", "Restore original pose"),
           ("실험을 종료하고 몸동작 모드를 끕니다. 다른 모드의 자세는 유지합니다.",
            "End any test and disable body motion. Other mods keep their own animation."))
    option("bMotionTransitions", ("이동 전환 관성", "Movement transition inertia"),
           ("이동 자세 전환 시 잔여 회전을 완화합니다. 실제 이동 속도는 그대로입니다.",
            "Ease residual rotation during transitions. Physical speed stays unchanged."))
    option("fBodyStrength", ("전체 몸동작 강도", "Overall body motion strength"),
           ("이 값을 바꾸면 몸동작만 사용자 지정으로 바뀝니다. 이동 속도는 그대로입니다.",
            "Editing selects Custom for body motion. Movement speeds stay unchanged."), (0,1.5,.05))
    option("bAccelerationLean", ("가속 시 기울기", "Acceleration lean"),
           ("앞으로 가속할 때 몸통을 기울이는 효과를 계산합니다.",
            "Model torso lean as forward speed builds."))
    option("bDecelerationLean", ("감속 시 기울기", "Deceleration lean"),
           ("감속할 때 무게중심이 낮아지는 정도를 계산합니다.",
            "Model the body settling lower as movement slows."))
    option("bDirectionalLean", ("좌우 기울기", "Directional lean"),
           ("좌우 이동 속도와 가속도에 맞춰 몸통의 기울기를 계산합니다.",
            "Model sideways lean from lateral speed and acceleration."))
    option("bTurnInertia", ("회전 관성", "Turn inertia"),
           ("방향을 바꿀 때 몸통의 회전 반응을 계산합니다.",
            "Model torso rotation when direction changes."))
    option("bShoulderInertia", ("어깨 관성", "Shoulder inertia"),
           ("E 단계에서 몸통을 따라오는 어깨 움직임을 조절합니다.",
            "Control shoulder lag in stage E."))
    option("bWeaponWeight", ("무기 무게 반영", "Weapon weight influence"),
           ("장착한 총기의 무게로 관성을 조정합니다. 확인할 수 없으면 기본 배율을 씁니다.",
            "Use equipped gun weight for inertia. Missing data uses neutral scaling."))
    option("bHeadStabilization", ("머리 안정화", "Head stabilization"),
           ("머리의 반응을 완화합니다. 카메라를 강제로 돌리지 않습니다.",
            "Model a steadier head response. Camera direction stays under player control."))
    option("fADSMotionStrength", ("조준 중 몸동작 강도", "ADS motion strength"),
           ("조준 시 몸동작 배율입니다. 조준과 양손 파지 보호를 우선합니다.",
            "Scale motion while aiming. Aim and weapon grip protection take priority."), (0,1,.01))
    option("fRecoveryStrength", ("복귀 시간 배율", "Recovery strength"),
           ("값이 클수록 원래 자세로 천천히 돌아옵니다. 1은 기본 복귀 시간입니다.",
            "Higher values slow the return to the original pose. 1 is normal time."), (.25,2,.05))
    section("슬라이딩 전환", "Slide transitions")
    option("bAdvancedInertialization", ("고급 관성 보간 사용", "Enable advanced inertialization"),
           ("스무더스텝 슬라이딩 전환을 부드럽게 합니다. 위 몸동작 설정과 독립적입니다.",
            "Smooth SmootherStep slide transitions independently of body motion."))
    option("fSlideTransitionStrength", ("슬라이딩 전환 강도", "Slide transition strength"),
           ("슬라이딩 보간 강도를 조절합니다. 0은 기존 곡선으로 돌아갑니다.",
            "Adjust slide smoothing. Zero returns to the original curve."), (0,1.5,.05))

    section("관절별 미세 조절", "Individual joints")
    for stem, kr, en in JOINTS:
        option("i" + stem + "HalfMs", (kr + " 반감기", en + " half-life"),
               ("값이 크면 해당 관절이 더 천천히 반응합니다.",
                "Higher values slow the response of this joint."), (25,150,5), unit="ms")
        option("f" + stem + "Gain", (kr + " 강도", en + " strength"),
               ("0은 해당 관절의 추가 회전을 끕니다. 관절별 안전 제한은 유지됩니다.",
                "Zero disables this joint's contribution. Safety limits remain in effect."), (0,1.5,.05))

    page("개발자 실험", "Developer Test")
    section("안전 및 진단", "Safety and diagnostics")
    info("DirectBoneAllowed=0인 INI에서는 관절에 직접 적용할 수 없습니다.",
         "DirectBoneAllowed=0 in the plugin INI locks out both live joint options.")
    info("실험 중에는 몸동작 적용을 멈춥니다. 게임 로드 시 실험은 자동으로 시작되지 않습니다.",
         "Testing suspends body motion. A saved request never starts a test at game launch.")
    button("EmergencyStop", ("긴급 중단 및 요청 해제", "Stop and clear requests"),
           ("두 적용 요청을 끄고 긴급 중단을 켭니다. 메뉴를 닫으면 안전하게 복원합니다.",
            "Turn off both requests and engage emergency disable. Close this menu to restore."))
    option("bMotionEmergency", ("긴급 중단", "Emergency disable"),
           ("두 관절 적용 요청을 해제합니다. 다시 실험하려면 긴급 중단을 먼저 끄세요.",
            "Clear both joint requests. Switch this off before enabling a new test."))
    option("bMotionDiagnostics", ("몸동작 진단 기록", "Motion diagnostics"),
           ("09에서 기본 로그를 켜고 텍스트 로그의 E6Pose로 두 모드의 단계를 확인하세요.",
            "Enable logging on page 09. Check E6Pose in the text log for both test modes."))
    section("적용 대상 한 곳", "One selected joint")
    option("iBoneTarget", ("대상 관절", "Target bone"),
           ("개발자 실험 전용입니다. 일반 플레이의 관절 단계는 바뀌지 않습니다.",
            "Only for the developer test. Does not change the body motion stage."),
           choices=(["척추 1", "척추 2", "골반", "왼쪽 쇄골", "오른쪽 쇄골", "목"],
                    ["SPINE1", "SPINE2", "Pelvis", "Left collarbone", "Right collarbone", "Neck"]))
    section("6초간 한 번만 실험", "One six-second test")
    option("iBoneAxis", ("실험 회전축", "Test axis"),
           ("단일 관절 실험에서 사용할 로컬 회전축입니다.",
            "Select a local rotation axis for the single test."), choices=(["X","Y","Z"],["X","Y","Z"]))
    option("fBoneDegrees", ("실험 회전 각도", "Test rotation"),
           ("음수와 양수는 서로 반대 방향입니다. 작은 각도부터 확인하세요.",
            "The sign selects rotation direction. Start with a small angle."), (-10,10,1), unit="°")
    button("StartTrial", ("실험 시작", "Start test"),
           ("안정된 3인칭에서 2초 대기, 1초 회전, 2초 유지, 1초 복귀합니다.",
            "Once third person is stable, settle 2s, turn 1s, hold 2s and return 1s."))
    button("StartTrial", ("다시 실행", "Restart test"),
           ("같은 관절과 각도로도 다시 실행할 수 있습니다. 메뉴를 닫아 적용하세요.",
            "Run again even with the same joint and angle. Close the menu to apply."))
    button("PauseTrial", ("일시 중지 / 계속", "Pause / resume"),
           ("요청한 실험을 멈추거나 이어서 진행합니다.",
            "Pause or resume the requested test."))
    button("StopTrial", ("실험 종료", "Stop test"),
           ("선택한 일반 몸동작 모드로 돌아갑니다.",
            "End the test and return to the selected motion mode."))
    button("ReadStatus", ("실험 단계 재조회", "Read back test status"),
           ("메뉴를 닫고 현재 단계와 그래프 상태를 확인합니다.",
            "Close this menu to check the test phase and graph status."))

    page("절차적 애니메이션 실험실","Procedural Motion Lab")
    lab.controls(pages,ko,option,info,button,section,JOINTS)
    page("이동 제어권 관리자", "Movement Ownership")
    section("이동 권한", "Movement authority")
    option("iOwnershipMode", ("제어 방식", "Control mode"),
           ("메뉴 종료 후 기존 행동을 안전하게 마치면 적용됩니다.",
            "Applies after the menu closes and the current action releases control."),
           choices=(["기존 (Legacy)", "비교 (Shadow)", "활주 관리 (Managed Slide)", "전체 관리 (Managed Full)"],
                    ["Legacy", "Shadow", "Managed Slide", "Managed Full"]))
    info("기존 경로를 유지하거나 비교 모드로 두 방식을 대조합니다.",
         "Legacy keeps the previous path. Shadow compares decisions while Legacy writes.")
    info("활주 관리부터 추진을, 전체 관리에서는 질주와 이동도 관리합니다.",
         "Managed Slide controls slide propulsion. Managed Full also governs sprint and gait.")
    section("공통 입력 버퍼", "Movement input buffer")
    info("전체 관리 모드에서 일반 질주와 전술 질주 입력을 조절합니다.",
         "Choose Managed Full above to use the regular and tactical sprint buffers.")
    option("bSprintBuffer", ("질주 입력 버퍼 사용", "Enable sprint input buffer"),
           ("일반 질주와 전술 질주 입력을 전환 중에만 잠시 보존합니다.",
            "Keep regular and tactical sprint requests during transitions only."))
    option("iSprintBufferMs", ("질주 입력 보존 시간", "Sprint buffer"),
           ("정상 입력은 즉시 시작합니다. 0은 입력 보존을 끕니다.",
            "Eligible presses start immediately. Set to 0 to disable buffering."),
           (0,500,10), unit="ms")
    option("iTacticalBufferMs", ("전술 질주 입력 보존 시간", "Tactical sprint buffer"),
           ("04에서 전술 질주를 켠 경우 적용합니다. 0은 입력 보존을 끕니다.",
            "Applies when tactical sprint is enabled on page 04. Set to 0 to disable buffering."),
           (0,500,10), unit="ms")
    section("질주 입력 및 재진입 설정", "Sprint input and reentry")
    option("bSprintHoldRetry", ("Shift 유지 중 재검증", "Recheck while Shift is held"),
           ("전환이 끝나면 현재 질주 입력과 이동 조건을 다시 확인합니다.",
            "Recheck held sprint and movement intent when the transition clears."))
    option("bSprintRapid", ("빠른 질주 재진입", "Rapid sprint reentry"),
           ("이전 질주 종료가 확인되면 빠른 재입력을 처리합니다.",
            "Accept a quick new press once the previous sprint ends."))
    option("bSprintAfterSlide", ("기립 후 재질주", "Resume sprint after standing"),
           ("10의 질주 자동 복귀도 켜야 합니다. 기립 후 유지한 입력을 확인합니다.",
            "Check held input after standing. Also enable Resume sprint on page 10."))
    option("bSprintTrace", ("재진입 진단 기록", "Log sprint reentry"),
           ("질주 입력과 재시도 결과를 기록합니다. 09의 로그를 켜세요.",
            "Log sprint input and retries. Enable the main log on page 09."))
    option("bSprintHUD", ("입력 상태 화면 표시", "Show sprint input HUD"),
           ("3인칭에서 입력과 남은 시간을 표시합니다. 제어권 표시보다 우선합니다.",
            "Show input and time remaining in third person. Takes priority over ownership HUD."))
    section("입력 보존 시간 일괄 설정", "Buffer presets")
    info("두 질주에 함께 적용합니다. 시간은 위에서 개별 조절할 수 있습니다.",
         "Apply to both sprint types. Use the sliders above to customize each one.")
    for window, kr, en in BUFFER_PRESETS:
        title = (f"{kr} ({window} ms)", f"{en} ({window} ms)")
        button(f"SprintWindow{window}", title,
               (f"입력 버퍼를 켜고 두 시간을 {window}ms로 설정합니다.",
                f"Enable the buffer and set both windows to {window} ms.") if window else
               ("입력 버퍼를 끄고 두 시간을 0ms로 설정합니다.",
                "Disable the buffer and set both windows to 0 ms."))
    section("상태 확인", "Diagnostics")
    option("bOwnershipHUD", ("이동 제어권 상태 표시", "Show ownership HUD"),
           ("3인칭에서 현재 행동과 이동 권한 및 복구 상태를 표시합니다.",
            "Show the current action, movement authority and recovery state in third person."))
    option("bOwnershipDiff", ("비교 판정 차이 기록", "Log decision differences"),
           ("비교 모드에서 기존 방식과 관리자의 판정이 다를 때 기록합니다.",
            "In Shadow mode, log disagreements between the legacy and managed paths."))
    option("bLeaseTrace", ("제어권 상세 진단 기록", "Detailed ownership log"),
           ("제어권과 반환 과정을 기록합니다. 기본 로그를 켜세요.",
            "Record ownership and releases. Enable the main log on page 09."))
    info("11번 슬라이딩 복구 대시보드에서 감시 상태와 세대·세션을 확인하세요.",
         "Page 11 shows the slide watchdog, generation, session and recovery counters.")
    button("SaveOwnership", ("현재 소유권 진단 저장", "Save ownership snapshot"),
           ("현재 담당자와 차단 사유를 로그에 한 번 기록합니다.",
            "Write one snapshot of current owners and blocking conditions to the log."))
    section("수동 복구", "Manual recovery")
    info("한 번에 하나만 선택한 뒤 메뉴를 닫으세요. 마지막 요청을 처리합니다.",
         "Select one action and close the menu. The latest request takes precedence.")
    button("CheckMovement", ("WOF 이동 상태 재검증", "Recheck WOF movement"),
           ("안전할 때 질주와 활주 자격을 다시 검사합니다. 이전 입력은 재생하지 않습니다.",
            "Recheck sprint and slide eligibility when safe. Earlier inputs are not replayed."))
    button("ClearOwnedSlide", ("활주 종료 후 수동 재검증", "Stop slide and recheck"),
           ("진행 중인 WOF 활주를 종료하고 하체 자세 정리 후 자격을 다시 확인합니다.",
            "Stop WOF sliding, request lower-body cleanup and recheck when safe."))
    button("CheckSprint", ("UnifiedGraph 재검증", "Recheck UnifiedGraph"),
           ("다음 안전한 질주 진입 기회에 그래프 자격을 재확인합니다.",
            "Recheck graph eligibility at the next safe sprint entry."))
    button("ClearOwnedMovement", ("WOF 이동 긴급 정리", "Release WOF movement"),
           ("WOF가 맡은 이동만 정리합니다. 외부 모드와 엔진 행동은 유지합니다.",
            "Release WOF movement while preserving engine and external actions."))

    page("동적 카메라 스튜디오", "Dynamic Camera Studio")
    section("기본 카메라", "Base camera")
    option("bCam7Enable", ("동적 카메라 사용","Enable dynamic camera"),
           ("3인칭에만 적용합니다. 이동과 신체 관성은 유지합니다.",
            "Enable third-person camera motion. Movement and body motion stay active."))
    option("iCam7Preset", ("동적 효과 프리셋","Motion preset"),
           ("효과만 끄면 구도는 유지합니다. 바닐라는 모든 보정을 끕니다.",
            "Motion off keeps framing. Vanilla clears all camera changes."),
           choices=(["바닐라","미세 50%","기준 100%","전술 150%","강화 200%","쇼케이스 300%","사용자 설정","익스트림 500%",
                     "실험 750%","최대 시험 1000%","동적 효과만 끄기"],
                    ["Vanilla","Subtle 50%","Reference 100%","Tactical 150%","Enhanced 200%","Showcase 300%","Custom","Extreme 500%",
                     "Experimental 750%","Maximum Test 1000%","Motion off"]))
    option("iCam7Custom", ("사용자 전체 강도","Custom strength"),
           ("조절 시 사용자 설정으로 변경합니다. 0은 바닐라입니다.",
            "Changing this slider selects Custom. Zero restores vanilla."),(0,1000,5),unit="%")
    option("bCam7Legacy", ("기존 E7.1.1 300% 비교","Compare with E7.1.1 at 300%"),
           ("켜면 구버전 카메라가 우선합니다. 끄면 현재 프리셋으로 돌아갑니다.",
            "Override the active preset with E7.1.1 at 300%. Turn off to resume Studio."))
    button("StopCamera7", ("즉시 모든 보정 해제","Clear camera corrections"),
           ("카메라 시험을 중단하고 위치와 화각 보정을 해제합니다.",
            "Stop any test and clear position and field-of-view corrections."))
    section("어깨 시점", "Shoulder view")
    option("iCam7Shoulder", ("어깨 방향","Shoulder"),
           ("캐릭터를 기준으로 카메라가 위치할 쪽을 선택하세요.",
            "Choose the camera side relative to the character."),
           choices=(["중앙","오른쪽","왼쪽"],["Center","Right","Left"]))
    keys=["H","J","K","N","O","P","U","Y"]
    option("iCam7ShoulderKey", ("어깨 전환 키","Shoulder swap key"),
           ("게임과 다른 모드에서 쓰지 않는 키를 고르세요.",
            "Choose a key unused by the game and other mods."),
           choices=(["사용 안 함",*keys,"숫자패드 7","숫자패드 8","숫자패드 9"],
                    ["Disabled",*keys,"Num 7","Num 8","Num 9"]))
    option("bCam7AutoShoulder", ("자동 어깨 전환 실험","Auto shoulder experiment"),
           ("장애물에 의해 시점이 계속 눌릴 때 반대쪽을 시험합니다.",
            "Try the other side after sustained camera compression near a wall."))
    option("iCam7BaseDistance", ("기본 거리","Base distance"),
           ("기존 게임 시점 거리에 적용할 배율입니다.",
            "Scale the original camera distance before state modifiers."),(65,140,1),unit="%")
    option("iCam7BaseHeight", ("기본 높이","Base height"),
           ("게임 단위로 높이를 더합니다. 음수는 시점을 낮춥니다.",
            "Offset the pivot in game units. Negative values lower the camera."),(-25,40,1))
    option("iCam7BaseSide", ("좌우 위치 배율","Shoulder scale"),
           ("아래 수평 구도 목표에 적용할 배율입니다.",
            "Scale the horizontal framing targets below."),(0,200,5),unit="%")
    section("상태별 화면 구도", "Framing by state")
    info("19번의 프리셋에 맞춰 조절합니다. 넓은 화면은 화면비 보정을 확인하세요.",
         "Adjust the page 19 preset here. Check aspect correction there for ultrawide screens.")

    def framing(key,kr,en,high=140):
        option("iCam7"+key+"Side",(kr+" 좌우",en+" side"),
               ("화면 중앙에서 캐릭터까지의 목표 편차를 조절합니다.",
                "Set the intended character offset from the center of the screen."),(0,20,1),unit="%")
        option("iCam7"+key+"Distance",(kr+" 거리",en+" distance"),
               ("기본 시점 거리에 적용할 배율입니다.",
                "Set camera distance relative to your base framing."),(65,high,1),unit="%")

    for state in [("Idle","탐색","Explore"),("Ready","무기 준비","Weapon ready"),
                  ("Run","달리기","Run"),("Sprint","질주","Sprint"),("Tactical","전술 질주","Tactical sprint")]:
        framing(*state)
    section("상태 표시", "Monitoring")
    option("bCam7HUD", ("실시간 진단 표시","Show camera status"),
           ("카메라 관측 단계와 최근 적용값을 표시합니다.","Show observed camera level and last applied offset."))
    option("bCam7Detail", ("상세 카메라 기록","Camera detail log"),
           ("09번 로그 기록과 함께 사용합니다.","Enable logging on page 09 to record detailed camera samples."))
    info("16 검증 · 17 이동 · 18 전투 · 19 구도 · 20 조준 · 21 보정",
         "16 Tests / 17 Motion / 18 Combat / 19 Framing / 20 ADS / 21 Calibration")

    page("카메라 위치 검증", "Camera Proof")
    info("15번에서 카메라와 프리셋을 켠 뒤 3인칭에서 정지하세요.",
         "Enable a camera preset on page 15. Stand still in third person.")
    info("한 가지 시험을 선택하고 메뉴를 닫으세요. 마지막 요청만 실행합니다.",
         "Choose a test and close the menu. Only the last request runs.")
    section("정지 상태 시험", "Stationary tests")
    button("CameraProofAll", ("전체 자동 시험","Run all tests"),
           ("좌우, 높이, 거리 순서로 시험합니다. 각 시험 후 기준 위치로 복귀합니다.",
            "Test lateral, height and distance in order. Each test returns to baseline."))
    button("CameraProofA", ("A. 좌우 위치","A. Lateral position"),
           ("왼쪽으로 이동한 뒤 중앙으로 복귀하고 오른쪽을 시험합니다.",
            "Move left, return to center, then test the right side."))
    button("CameraProofB", ("B. 높이","B. Height"),
           ("기준 높이에서 오른 뒤 아래로 내려갔다가 복귀합니다.",
            "Rise, move down and return to the starting height."))
    button("CameraProofC", ("C. 거리","C. Distance"),
           ("기본 거리에서 멀어졌다가 가까워진 뒤 복귀합니다.",
            "Pull back, move closer, then return to the starting distance."))
    button("CameraProofCancel", ("시험 취소 및 복귀","Cancel and return"),
           ("시험을 중단하고 15번의 카메라 설정으로 돌아갑니다.",
            "End the test and return to the camera settings on page 15."))
    section("프리셋 자동 비교", "Preset comparison")
    button("CameraProofCompare", ("강도 자동 비교","Compare strengths"),
           ("끄기, 100, 200, 300, 500%와 사용자 강도를 차례로 시험합니다.",
            "Compare Off, 100, 200, 300, 500% and your custom strength."))
    section("위치 보정 상한", "Position limits")
    info("게임 단위입니다. 벽 근처에서는 실제 보정량이 더 작을 수 있습니다.",
         "Limits use game units. Walls can reduce actual displacement.")
    for axis,kr,en,cap in [("X","좌우 최대 보정","Lateral limit",150),
                          ("Y","전후 최대 보정","Distance limit",145),
                          ("Z","수직 최대 보정","Height limit",70)]:
        option("iCam7Limit"+axis,(kr,en),
               ("강도와 별개로 이 축의 최대 이동량을 제한합니다.",
                "Cap movement on this axis independently of camera strength."),(0,cap,1))
    option("bCam7Collision", ("추가 충돌 보호","Extra collision guard"),
           ("벽 근처에서 보정을 더 줄입니다. 엔진 충돌은 항상 유지됩니다.",
            "Attenuate further near walls. Native collision is always active."))
    info("검증 결과는 09번 로그와 15번 상세 카메라 기록을 켜고 확인하세요.",
         "For details, enable logging on page 09 and camera detail on page 15.")

    def strength(key,kr,en):
        option("iCam7"+key,(kr,en),
               ("0으로 끄거나 동작별 보정 강도를 조절합니다.",
                "Set to zero to disable this component or adjust its relative strength."),(0,200,5),unit="%")

    page("이동 관성과 리듬","Motion and rhythm")
    section("이동 관성","Movement response")
    for channel in [
        ("Side","좌우 추적","Lateral lag"),("Forward","전후 추적","Fore and aft lag"),
        ("Vertical","수직 추적","Vertical response"),("Accel","가속 반응","Acceleration"),
        ("Stop","감속 반응","Braking"),("Rebound","급정지 반동","Stop rebound"),
        ("Turn","방향 전환","Corner response"),("Distance","이동 거리 변화","Motion distance")]:
        strength(*channel)
    section("복귀 곡선","Return curve")
    option("iCam7Model", ("관성 모델","Motion model"),
           ("정지 목표를 추적할 때 사용하는 보간 방식입니다.",
            "Select the response curve for following a moving target."),
           choices=(["지수 감쇠","임계 감쇠","약한 반동"],["Exponential","Critical damping","Soft rebound"]))
    for key,kr,en in [("HorizontalMs","수평 복귀","Horizontal return"),("VerticalMs","수직 복귀","Vertical return"),
                      ("DepthMs","거리 복귀","Distance return"),("StopMs","급정지 복귀","Stop return")]:
        option("iCam7"+key,(kr,en),
               ("기준 복귀 시간입니다. 선택한 프리셋과 무기 무게에 따라 달라집니다.",
                "Reference return time. The active preset and weapon mass adjust it."),(100,600,5),unit="ms")
    section("움직임 연출","Movement rhythm")
    for channel in [("WalkBob","걷기 진폭","Walking bob"),("Bob","달리기 진폭","Running bob"),
                    ("SprintBob","질주 진폭","Sprint bob"),("TacticalBob","전술 질주 진폭","Tactical bob"),
                    ("Pelvis","골반 연동","Pelvis response"),("Landing","착지 반응","Landing response")]:
        strength(*channel)
    option("iCam7Period", ("보행 주기","Gait period"),
           ("기준 주기 대비 리듬 길이입니다. 값이 클수록 느려집니다.",
            "Scale the estimated gait period. Larger values slow the rhythm."),(60,180,5),unit="%")
    info("Roll 보정은 회전 경로 검증 전까지 화면에 적용되지 않습니다.",
         "Roll output is disabled pending rotation and alignment verification.")

    page("전투와 슬라이딩","Combat and slides")
    section("전투 카메라","Combat camera")
    info("조준 시점과 관성 감쇠는 20번에서 조절하세요.",
         "Set ADS framing and motion damping on page 20.")
    strength("Reload","재장전 중 반응","Reload response")
    option("bCam7Weight", ("무기 무게 반영","Equipped weapon mass"),
           ("실제 개조 후 무게로 반응을 조절합니다.","Use equipped instance weight for amplitude and recovery."))
    option("iCam7WeightInfluence", ("무기 무게 영향","Weapon mass influence"),
           ("무기 무게에 따른 반응 차이를 조절합니다.",
            "Control how much weapon mass changes the response."),(0,100,5),unit="%")
    section("무기별 반응 강도","Weapon response")
    info("기본 및 미분류에는 무기 수납 상태도 포함됩니다.",
         "The general setting also covers holstered weapons.")
    for suffix,kr,en in [("General","기본 및 미분류","General and unknown"),("Pistol","권총","Pistol"),
                          ("SMG","기관단총","Submachine gun"),("Rifle","소총","Rifle"),
                          ("Shotgun","산탄총","Shotgun"),("Sniper","저격소총","Sniper rifle"),
                          ("Heavy","중화기","Heavy")]:
        option("iCam7Gain"+suffix, (kr,en),
               ("무기 무게 반영을 켜고 이 분류의 카메라 반응을 조절하세요.",
                "Enable weapon mass to adjust the camera response for this group."),(0,200,5),unit="%")
    section("슬라이딩 카메라","Slide framing")
    option("bCam7Slide", ("슬라이딩 카메라","Slide camera"),
           ("실제 슬라이딩 진행률에 따라 하강하고 기립합니다.",
            "Follow the actual slide progress through entry, glide and recovery."))
    framing("Slide","활주","Slide")
    option("iCam7SlideDrop", ("진입 하강량","Slide drop"),
           ("게임 단위로 활주 중 하강량을 설정합니다.",
            "Set the vertical drop during the slide in game units."),(0,55,1))
    for key,kr,en in [("SlideDelay","하강 지연","Descent delay"),("RiseDelay","기립 지연","Rise delay")]:
        option("iCam7"+key,(kr,en),("해당 단계의 카메라 반응을 늦춥니다.",
               "Delay camera tracking during this phase."),(0,250,5),unit="ms")
    strength("SlideSideLag","측면 관성","Side inertia")
    option("iCam7SlideStability", ("활주 중 안정성","Glide stability"),
           ("높을수록 활주 중 흔들림을 줄입니다.",
            "Suppress more motion during the glide at higher values."),(0,100,5),unit="%")
    strength("Rise","기립 추적","Rise tracking")
    strength("RiseBounce","기립 반동","Rise rebound")
    section("동적 화각 실험","Dynamic FOV experiment")
    option("bCam7FOV", ("동적 화각 사용","Enable dynamic FOV"),
           ("기본은 꺼짐입니다. 조준 중에는 기존 화각을 유지합니다.",
            "Optional lens effect. Aiming retains native field of view."))
    info("수치는 각도의 10배입니다. 예를 들어 40은 4도입니다.",
         "Values are in tenths of a degree. A value of 40 adds 4 degrees.")
    for key,kr,en,cap in [("Run","달리기","Run",60),("Sprint","질주","Sprint",70),
                          ("Tactical","전술 질주","Tactical sprint",70),("Slide","슬라이딩","Slide",70)]:
        option("iCam7FOV"+key,(kr+" 추가 화각",en+" FOV gain"),
               ("원래 화각에 더하는 값입니다. 0이면 이 동작에서 끕니다.",
                "Add to native FOV. Choose zero for no widening during this action."),(0,cap,1))

    page("카메라 구도 스튜디오","Camera Composition Studio")
    section("기본 화면 구도","Base framing")
    option("iCam7Composition", ("구도 프리셋","Composition preset"),
           ("바닐라는 원본, 바닐라+는 원본에 관성을 더합니다. 직접 조절은 사용자 설정을 선택하세요.",
            "Vanilla uses native framing. Vanilla+ adds motion. Custom lets you tune by state."),
           choices=(["바닐라","바닐라+","BO6 기준","BO6 전술","BO6 시네마틱","쇼케이스","익스트림","사용자 설정","MWII 기준"],
                    ["Vanilla","Vanilla+","BO6 Reference","BO6 Tactical","BO6 Cinematic","Showcase","Extreme","Custom","MWII Reference"]))
    option("iCam7CharScale", ("캐릭터 크기","Character size"),
           ("높이면 인물이 크게 보이고 낮추면 주변이 넓게 보입니다. 조준은 20번에서 조절하세요.",
            "Raise for a larger character or lower for a wider view. Tune ADS on page 20."),
           (75,125,1),unit="%")
    option("bCam7AspectAuto", ("화면비 자동 보정","Match aspect ratio"),
           ("켜면 넓은 화면에서도 높이를 기준으로 16대9 구도를 유지합니다. 끄면 전체 폭을 씁니다.",
            "Use height to keep a 16 by 9 center on wide screens. Disable to use the full width."))
    section("구도와 관성 분리","Separate framing and motion")
    info("15번에서 어깨 방향, 기본 거리, 높이, 좌우 위치를 조절하세요.",
         "Set shoulder, base distance, height and horizontal offset on page 15.")
    info("15번의 동적 효과 강도는 기본 거리와 조준 배율을 바꾸지 않습니다.",
         "Motion strength on page 15 leaves base distance and ADS zoom unchanged.")
    info("17 이동 관성 · 18 슬라이딩 · 20 조준 구도 · 21 보정 및 비교",
         "17 Inertia  /  18 Slides  /  20 ADS  /  21 Calibration and comparison")

    page("조준 구도","ADS framing")
    section("어깨너머 조준","Over-the-shoulder aim")
    option("iCam7ADSComposition", ("조준 구도 프리셋","ADS composition"),
           ("바닐라는 게임에 조준을 맡깁니다. 사용자 설정은 아래 거리와 높이, 좌우 값을 씁니다.",
            "Vanilla leaves aim to the game. Custom uses the distance, side and height below."),
           choices=(["바닐라","WOF 기준","WOF 전술","사용자 설정"],
                    ["Vanilla","WOF Reference","WOF Tactical","Custom"]))
    info("조준경과 외부 특수 시점에서는 기존 카메라가 우선합니다.",
         "Scopes and special views retain camera control.")
    option("iCam7ADSMin", ("조준 최소 거리","Minimum ADS distance"),
           ("높이면 덜 접근합니다. 보호를 켜면 최소 90, 끄면 최소 60입니다. 벽 충돌이 우선합니다.",
            "Raise for more room. Floor is 90 with guard, 60 without. Walls take priority."),
           (45,220,1))
    option("iCam7ADSZoom", ("조준 확대량","ADS magnification"),
           ("높일수록 인물이 커집니다. 조준 화각은 유지하며 안전 거리에서 멈춥니다.",
            "Raise to move closer within the distance limit. ADS FOV stays intact."),
           (80,120,1),unit="%")
    option("iCam7ADSIn", ("조준 진입 시간","ADS entry time"),
           ("줄이면 조준 구도로 빨리 바뀝니다. 마우스 회전에는 영향을 주지 않습니다.",
            "Lower for a faster move into aim. Mouse rotation stays immediate."),(50,600,10),unit="ms")
    option("iCam7ADSOut", ("조준 해제 시간","ADS exit time"),
           ("늘리면 조준 해제 후 이동 구도로 천천히 복귀합니다.",
            "Raise for a slower return to movement framing when you stop aiming."),(50,600,10),unit="ms")
    option("iCam7ADS", ("조준 관성 감쇠","ADS damping"),
           ("높이면 조준이 안정됩니다. 90%는 관성 10%를 남기고 100%는 모두 줄입니다.",
            "Raise to steady aim. At 90% damping, 10% of motion remains. At 100%, none remains."),
           (80,100,5),unit="%")
    option("bCam7FramingGuard", ("인물 가시성 보호","Protect visibility"),
           ("유효한 투영값으로 구도를 점검합니다. 꺼도 기본 안전 제한은 유지됩니다.",
            "Check framing with valid projections. Hard safety limits remain active when off."))
    section("사용자 설정 전용","Custom ADS only")
    option("iCam7ADSDistance", ("조준 기본 거리","Base ADS distance"),
           ("높이면 조준 시 인물이 작아집니다. 낮춰도 안전 거리보다 가까워지지 않습니다.",
            "Raise to show more of the character. Lower to approach within safety limits."),
           (65,115,1),unit="%")
    option("iCam7ADSSide", ("조준 좌우 위치","ADS side offset"),
           ("높일수록 인물이 중앙에서 멀어집니다. 어깨 방향은 15번에서 고르세요.",
            "Raise to shift the character farther from center. Choose shoulder on page 15."),
           (0,20,1),unit="%")
    option("iCam7ADSHeight", ("조준 높이","ADS height"),
           ("양수는 조준 시점을 높이고 음수는 낮춥니다. 게임 단위입니다.",
            "Positive values raise the view in game units. Negative values lower it."),(-25,35,1))

    page("자동 보정과 진단","Framing diagnostics")
    section("화면 투영 보정","Projection calibration")
    option("bCam7Calibrate", ("화면 구도 자동 보정","Automatic framing"),
           ("정지 상태에서 렌즈와 관절 투영이 확인될 때만 구도를 미세 조정합니다.",
            "Trim only at rest with verified lens and joint projections."))
    option("bCam7CorrectHead", ("머리 위치 반영","Use head position"),
           ("자동 보정 시 머리의 화면 위치를 기준에 포함합니다.",
            "Include the projected head in automatic framing."))
    option("bCam7CorrectShoulder", ("어깨 위치 반영","Use shoulder position"),
           ("자동 보정 시 양쪽 어깨의 중심을 기준에 포함합니다.",
            "Include the midpoint between shoulders in automatic framing."))
    option("iCam7CorrectionMax", ("최대 보정량","Maximum correction"),
           ("자동 보정의 최대 이동량입니다. 줄이면 인물의 동작을 덜 따라갑니다.",
            "Limit automatic travel in game units. Lower to follow body motion less."),(0,20,1))
    option("iCam7CorrectionMs", ("보정 반응 시간","Correction response"),
           ("높이면 구도를 천천히 조절해 짧은 움직임에 덜 흔들립니다.",
            "Raise to smooth out brief motion with a slower framing adjustment."),(100,900,10),unit="ms")
    option("iCam7Deadzone", ("보정 무시 범위","Framing dead zone"),
           ("화면 높이 대비 오차가 이 값보다 작으면 따라가지 않습니다. 높이면 더 안정적입니다.",
            "Ignore errors below this share of screen height. Raise for a steadier view."),
           (0,10,1),unit="%")
    section("구도 진단","Framing diagnostics")
    option("bCam7CompositionHUD", ("화면 투영 좌표 표시","Show projection data"),
           ("목표와 투영 좌표, 오차, 거리, 화각을 표시합니다. 물결표는 추정값입니다.",
            "Show targets, projections, error, distance and FOV. A tilde marks estimates."))
    button("CameraProofFraming", ("구도 자동 비교","Compare framing"),
           ("원본, MWII 기준, BO6 기준, 현재 구도를 각 5초간 비교합니다. 16번에서 취소하세요.",
            "Compare native, MWII, BO6 and current framing for 5 seconds each. Cancel on page 16."))

    page("카메라 자동 보정", "Camera calibration")
    section("영상 기반 프리셋", "Video profiles")
    option("iCam7Look74", ("구도와 움직임", "Framing and dynamics"),
           ("선택 후 19번에서 구도만 다시 바꿀 수 있습니다. 강도는 15번에서 조절합니다.",
            "Choose a look, then override framing on page 19. Adjust motion on page 15."),
           choices=tuple([prefix, "MWII_Reference", "MWII_AutoCalibrated_01", "MWII_Enhanced",
                     "BO6_Reference", "BO6_AutoCalibrated_01", "BO6_Enhanced",
                     "WOF Signature Camera · "+suffix]
                    for prefix, suffix in (("19번 구도 사용", "실험"), ("Follow page 19", "Experimental"))))
    info("15번의 카메라와 19번의 구도를 켜고 구버전 비교를 끄세요.",
         "Enable pages 15 and 19. Turn off the E7.1.1 comparison.")
    button("CompareAuto74", ("기준 ↔ 자동 보정", "Reference ↔ calibrated"),
           ("선택한 계열의 기준값과 자동 보정값을 번갈아 적용합니다.",
            "Switch the selected family between reference and auto calibration."))
    button("Signature74", ("WOF 추천 카메라 시험", "Try WOF Signature"),
           ("MWII 전투 구도와 BO6 기동 효과를 결합한 실험 프리셋입니다.",
            "Try MWII combat framing and BO6 movement responses together."))
    section("조준 전환", "ADS transitions")
    option("bCam7PreventCenter", ("조준 시 어깨 방향 유지", "Hold shoulder through ADS"),
           ("조준 전환 중 머리 중앙을 지나지 않도록 같은 쪽 어깨를 유지합니다.",
            "Keep the same shoulder through aim changes to reduce center crossings."))
    option("iCam7ADSMicro", ("조준 중 미세 움직임", "ADS micro motion"),
           ("조준 중 미세 움직임입니다. 100은 평소의 최대 15%, 0은 꺼짐입니다.",
            "At 100 retain up to 15% of micro motion in ADS. Zero disables it."), (0,100,5), unit="%")
    section("카메라 설정 보관", "Camera snapshot")
    info("한 칸에 저장합니다. 백업이나 복원 후 메뉴를 닫고 다시 여세요.",
         "One slot. Close and reopen the menu after saving or restoring.")
    button("SaveCamera74", ("설정 백업 및 내보내기", "Back up and export settings"),
           ("현재 카메라 설정을 사용자 INI의 Store74 항목에 덮어씁니다.",
            "Replace the Store74 bank in your MCM INI with current camera settings."))
    button("RestoreCamera74", ("이전 설정 복원", "Restore saved snapshot"),
           ("저장된 카메라 설정이 있으면 불러옵니다. 신체 관성은 유지됩니다.",
            "Load the saved camera settings if available. Body motion stays unchanged."))
    button("DefaultsCamera74", ("카메라 전체 초기화", "Reset all camera pages"),
           ("15~27번을 기본값으로 복원합니다. 보관한 설정은 유지됩니다.",
            "Reset pages 15 to 27. The saved snapshot remains available."))

    page("미세 움직임과 무게", "Micro motion and weight")
    section("신체 리듬과 충격", "Rhythm and impulses")
    for key, kr, en, hint, description in (
        ("Breath", "정지 호흡", "Idle breathing", "가만히 서 있을 때의 미세한 움직임", "idle breathing"),
        ("MicroSide", "좌우 리듬", "Lateral rhythm", "걸음에 맞춰 좌우로 흔들리는 폭", "side-to-side motion"),
        ("MicroUp", "수직 리듬", "Vertical rhythm", "달릴 때 위아래로 움직이는 폭", "vertical motion"),
        ("FootImpulse", "발 디딤 충격", "Footfall impulse", "발을 디딜 때 짧게 전해지는 충격", "brief footfall impulses"),
    ):
        option("iCam7"+key, (kr,en),
               (hint+" 강도입니다. 0이면 끕니다.", "Raise to increase "+description+". Zero disables it."),
               (0,200,5), unit="%")
    option("iCam7ImpactMs", ("충격 복귀 시간", "Impact recovery"),
           ("늘리면 충격 후의 잔여 움직임이 오래 남습니다.",
            "Increase to let motion linger longer after impact."), (50,500,10), unit="ms")
    info("걸음은 17번, 무게는 18번, 사격 충격은 26번에서 조절합니다.",
         "Use page 17 for gait, 18 for weapon weight and 26 for shot impacts.")
    section("장착 무게의 영향", "Equipped mass response")
    info("18번에서 무게 반영을 켜세요. 0이면 해당 무게 차이만 끕니다.",
         "Enable weight on page 18. Zero ignores mass for that response.")
    for key, kr, en, hint, description in (
        ("Frequency", "스프링 속도", "Spring frequency", "스프링 속도", "spring speed"),
        ("Damping", "감쇠", "Damping ratio", "잔여 진동", "residual bounce"),
        ("Lag", "위치 지연", "Position lag", "위치 추적 지연", "tracking lag"),
        ("Accel", "가속 반응", "Acceleration", "가속 시 후퇴량", "pullback under acceleration"),
        ("Stop", "감속 반응", "Deceleration", "제동 시 전진량", "forward carry on braking"),
        ("Turn", "급반전 관성", "Turn inertia", "급반전 관성", "inertia during turns"),
        ("Foot", "발 디딤 충격", "Footfall response", "발을 디딜 때의 충격", "footfall impulses"),
        ("Recovery", "복귀 시간", "Recovery time", "원위치 복귀 시간", "recovery time"),
    ):
        option("iCam7Mass"+key, (kr,en),
               ("높이면 무기 무게에 따른 "+hint+" 차이가 커집니다.",
                "Raise to vary "+description+" more with weapon weight."),
               (0,200,5), unit="%")

    page("관절 카메라 실험실", "Bone camera lab")
    section("실제 관절 움직임", "Skeleton motion")
    option("iCam7BonePreset", ("관절 반영 프리셋", "Bone motion preset"),
           ("높이면 실제 자세 변화가 더 크게 전해집니다. 끄면 관절 반영만 중지합니다.",
            "Raise to follow more of the actor's pose. Off removes bone motion only."),
           choices=(["끄기","미세 5%","자연 10%","동적 20%","쇼케이스 35%","익스트림 50%"],
                    ["Off","Subtle 5%","Natural 10%","Dynamic 20%","Showcase 35%","Extreme 50%"]))
    option("iCam7BoneMode", ("A/B 비교", "A/B comparison"),
           ("C와 D는 위 프리셋을 켜세요. 기본 구도와 신체 관성은 유지됩니다.",
            "Enable a bone preset for C and D. Framing and body motion stay unchanged."),
           choices=(["A 기본 구도","B 동적 효과","C 관절","D 동적 효과 + 관절"],
                    ["A Base","B Dynamics","C Bones","D Dynamics + bones"]))
    button("StopBones74", ("관절 반영 즉시 해제", "Stop bone motion"),
           ("관절 반영만 끕니다. A/B 비교 선택과 동적 효과 설정은 유지합니다.",
            "Disable only the bone layer. Keep the A/B mode and dynamics settings."))
    for key, kr, en, hint, description in (
        ("Gain", "전체 관절 강도", "Overall gain", "모든 관절의 영향", "overall influence"),
        ("X", "수평 움직임", "Lateral motion", "어깨 방향으로 움직이는 폭", "side-to-side travel"),
        ("Y", "전후 움직임", "Depth motion", "앞뒤로 움직이는 폭", "fore-aft travel"),
        ("Z", "수직 움직임", "Vertical motion", "위아래로 움직이는 폭", "vertical travel"),
        ("Rotate", "회전 반영", "Rotation gain", "관절의 회전에 따른 위치 변화", "reaction to joint rotation"),
        ("Rhythm", "보행 리듬 반영", "Gait response", "걸음의 반복 움직임", "gait motion"),
    ):
        option("iCam7Bone"+key, (kr,en),
               (hint+" 강도입니다. 0이면 꺼집니다.",
                "Raise to increase "+description+". Zero disables it."),
               (0,200,5), unit="%")
    option("iCam7BoneADS", ("조준 감쇠", "ADS damping"),
           ("조준 중 관절 반영을 줄입니다. 0은 평소의 최대 15%, 100은 꺼짐입니다.",
            "In ADS retain up to 15% at zero damping. At 100 bone motion stops."), (0,100,5), unit="%")
    option("iCam7BoneFilter", ("고주파 필터", "High frequency filter"),
           ("높이면 빠른 떨림이 줄고 짧은 동작도 부드러워집니다.",
            "Increase to smooth out rapid motion and jitter."), (0,100,5), unit="%")
    option("iCam7BoneLimit", ("위치 변화 상한", "Position cap"),
           ("게임 단위의 10배로 표시합니다. 30은 최대 3단위입니다.",
            "In tenths of a game unit. 30 allows up to 3 units."), (0,80,1))
    option("iCam7BoneRoll", ("기울기 계산 상한", "Roll preview cap"),
           ("0.1도 단위입니다. 계산 결과만 제한하며 실제 화면을 기울이지 않습니다.",
            "In tenths of a degree. Caps the preview only. The screen stays level."), (0,15,1))

    page("관절별 카메라", "Per-joint camera")
    info("24번에서 관절 반영을 켜세요. 신체 애니메이션은 변하지 않습니다.",
         "Enable bone motion on page 24. Body animation stays unchanged.")
    for suffix, kr, en in JOINTS:
        section(kr,en)
        short=suffix.replace("Clavicle","")
        option("iCam7BonePos"+short, (kr+" 위치", en+" position"),
               ("해당 관절의 위치 변화가 카메라에 더 많이 전해집니다. 0이면 끕니다.",
                "Raise to follow this joint's position more closely. Zero disables it."),
               (0,200,5), unit="%")
        option("iCam7BoneRot"+short, (kr+" 회전", en+" rotation"),
               ("이 관절의 회전에 대한 반응을 키웁니다. 0이면 끕니다.",
                "Raise to react more to this joint's rotation. Zero disables it."),
               (0,200,5), unit="%")

    page("사격 카메라 실험실", "Gunplay Camera Lab")
    section("발사 충격", "Shot response")
    info("메뉴를 닫으면 적용됩니다. 22번에서 카메라 설정을 백업할 수 있습니다.",
         "Close the menu to apply. Page 22 backs up all camera settings.")
    option("bCam7GunEnable", ("사격 카메라 활성화", "Enable gunplay camera"),
           ("끄면 발사 시 카메라 충격이 사라집니다. 총기 자체의 반동은 유지됩니다.",
            "Turn off the camera impulse on firing. Weapon recoil stays unchanged."))
    option("iCam7GunPreset", ("사격 프리셋", "Gunplay preset"),
           ("전술은 차분하고 강한 충격은 묵직합니다. 이전 모드는 E7.4와 비교할 때 쓰세요.",
            "Tactical softens shots. Heavy Impact adds weight. Use Legacy to compare with E7.4."),
           choices=(["끄기","전술","MWII","BO6","강한 충격","WOF 시그니처","사용자 설정","이전 E7.4"],
                    ["Off","Tactical","MWII","BO6","Heavy Impact","Signature","Custom","Legacy E7.4"]))
    for key, kr, en, hint, description, low, high in (
        ("ShotImpulse", "전체 사격 충격 강도", "Overall shot strength",
         "높이면 발사 시 카메라가 더 크게 움직입니다. 0이면 사격 충격을 끕니다.",
         "Raise to emphasize each shot. Zero removes the shot impulse.", 0,200),
        ("GunVertical", "수직 반동", "Vertical kick",
         "높이면 발사 순간 카메라가 위로 더 크게 들립니다.",
         "Increase for more upward camera travel on firing.", 0,200),
        ("GunBack", "후방 충격", "Kickback",
         "높이면 사격할 때 카메라가 뒤로 더 밀립니다.",
         "Increase to push the camera farther back on each shot.", 0,200),
        ("GunSide", "좌우 진동", "Lateral vibration",
         "높이면 좌우 움직임이 커집니다. 화면을 안정시키려면 낮추세요.",
         "Increase side-to-side motion. Lower it for steadier framing.", 0,200),
        ("GunRoll", "기울기 계산 강도", "Roll preview strength",
         "높이면 기울기 계산값이 커집니다. 실제 화면은 기울이지 않습니다.",
         "Increase the calculated roll preview. The screen stays level.", 0,200),
        ("GunAbsorb", "충격 흡수 강도", "Impact absorption",
         "높이면 사격 충격을 더 흡수합니다. 반동을 강조하려면 낮추세요.",
         "Raise to absorb more of the impulse. Lower for a sharper kick.", 0,200),
        ("GunReturn", "원점 복귀 속도", "Return speed",
         "높이면 사격 후 카메라가 더 빨리 원래 구도로 돌아갑니다.",
         "Increase for a quicker return to the original framing.", 25,200),
        ("GunDown", "하향 반동 허용 상한", "Downward rebound limit",
         "높이면 복귀 시 기준점 아래로 더 내려갈 수 있습니다. 0이면 막습니다.",
         "Raise to allow more rebound below the resting height. Zero blocks it.", 0,100),
        ("GunTail", "연사 종료 여진", "Burst aftershock",
         "높이면 연사를 멈춘 뒤 잔여 움직임이 커집니다.",
         "Increase the residual movement after a burst.", 0,200),
        ("GunADS", "조준 중 충격 감쇠", "ADS shot damping",
         "높이면 조준 중 사격 충격이 줄어듭니다.",
         "Increase to reduce camera impulses while aiming.", 0,100),
        ("GunBone", "사격 중 관절 연동", "Bone motion on firing",
         "24번 관절 반영 시 사격 중 남길 비율입니다. 수직 움직임은 제외합니다.",
         "Retain more of page 24 bone motion during shots. Vertical movement is excluded.", 0,100),
        ("GunReload", "재장전 카메라 반응", "Reload response",
         "높이면 재장전 중 카메라 움직임이 커집니다.",
         "Raise for a stronger camera response while reloading.", 0,200),
    ):
        option("iCam7"+key, (kr,en), (hint,description), (low,high,5), unit="%")

    page("무기별 사격 카메라", "Gunplay by weapon")
    section("무기 분류", "Weapon profile")
    weapon_gains = (
        ("General", "미분류 무기", "Unclassified weapons"),
        ("Pistol", "권총", "Pistols"),
        ("SMG", "기관단총", "Submachine guns"),
        ("Assault", "돌격소총", "Assault rifles"),
        ("Shotgun", "산탄총", "Shotguns"),
        ("Sniper", "저격소총", "Sniper rifles"),
        ("MG", "기관총", "Machine guns"),
        ("Heavy", "중화기", "Heavy weapons"),
        ("Battle", "전투소총", "Battle rifles"),
        ("Energy", "에너지 무기", "Energy weapons"),
    )
    option("iCam7GunOverride", ("무기 종류 지정", "Weapon override"),
           ("미인식 무기는 직접 지정하세요. 모든 무기에 적용되므로 교체 후 자동으로 돌리세요.",
            "Force a profile for unrecognized guns. Return to Auto when switching weapons."),
           choices=(["자동"]+[item[1] for item in weapon_gains[1:]]+["대물소총","미니건"],
                    ["Auto"]+[item[2] for item in weapon_gains[1:]]+["Anti-materiel rifle","Minigun"]))
    section("종류별 사격 충격", "Shot strength per class")
    info("대물소총은 저격소총, 미니건은 중화기 강도를 사용합니다.",
         "Anti-materiel rifles use sniper strength. Miniguns use heavy weapon strength.")
    for suffix, kr, en in weapon_gains:
        option("iCam7Gun"+suffix, (kr,en),
               ("이 종류의 발사 충격만 조절합니다. 100은 프리셋 강도, 0은 꺼짐입니다.",
                "Scale this class only. At 100 keep the preset strength. Zero removes the impulse."),
               (0,200,5), unit="%")

    for i, pagedata in enumerate(pages, start=1):
        pagedata["content"].append(dict(
            type="button", text=tr(("이 페이지 초기화", "Reset this page")),
            action=action(f"Reset{i}"),
            help=tr((f"{i:02} 페이지의 메뉴 값만 기본값으로 복원합니다.",
                     f"Restore the defaults on page {i:02} only."))))
    first = pages[0]["content"]
    shortcuts = [c for c in first if c.get("action",{}).get("function","")[:-2]
                 in ("Author","Status","Undo","Save","Load","List")]
    return {
        "modName": MOD, "displayName": "WOF - Omnimovement", "minMcmVersion": 2,
        "pluginRequirements": [],
        "content": [
            {"type": "section", "text": f"WOF   {RELEASE}   ·   rtg"},
            *shortcuts[:3],
            {"type":"text","text":tr(("01에서 저장 슬롯과 적용 항목을 선택한 뒤 저장하거나 불러오세요.",
                                      "Choose a slot and load scope on page 01 before saving or loading."))},
            *shortcuts[3:],
            {"type":"section","text":tr(("왼쪽 목록에서 선택", "Choose a page on the left"))},
            {"type":"text","text":tr(("01 프리셋 관리·공유   02~08 이동   10 슬라이딩   11~13 신체 관성",
                                      "01 Manage and share · 02–08 Movement · 10 Sliding · 11–13 Body motion"))},
            {"type":"text","text":tr(("15~25 카메라   26~27 사격   진단은 09, 14, 16, 21에서 확인하세요.",
                                      "15–25 Camera · 26–27 Gunplay · Diagnostics on 09, 14, 16 and 21"))},
            {"type":"text","text":tr(("메뉴를 닫으면 변경 사항이 적용됩니다. 재시작은 필요하지 않습니다.",
                                      "Close the menu to apply changes. No game restart is required."))}
        ],
        "pages": pages,
    }


def camera_actions(pages):
    # MCM remains the sole writer. Backup lives in the user's MCM INI, so
    # switching profiles or reverting the DLL leaves the slot recoverable.
    src = [
        "Function SelectLook8() Global",
        f'    int bank = MCM.GetModSettingInt("{MOD}", "iCam7Look74:WOF")',
        "    if bank > 0",
        "        int look = 8",
        "        if bank > 3",
        "            if bank < 7",
        "                look = 2",
        "            endif",
        "        endif",
        f'        MCM.SetModSettingInt("{MOD}", "iCam7Composition:WOF", look)',
        "        MCM.RefreshMenu()",
        "    endif",
        "EndFunction", "",
        "Function CompareAuto74() Global",
        f'    int bank = MCM.GetModSettingInt("{MOD}", "iCam7Look74:WOF")',
        "    if bank == 0",
        f'        int look = MCM.GetModSettingInt("{MOD}", "iCam7Composition:WOF")',
        "        if look > 1",
        "            if look < 5",
        "                bank = 4",
        "            endif",
        "        endif",
        "    endif",
        "    if bank == 2",
        "        bank = 1",
        "    elseif bank == 5",
        "        bank = 4",
        "    elseif bank == 4",
        "        bank = 5",
        "    elseif bank == 6",
        "        bank = 5",
        "    else",
        "        bank = 2",
        "    endif",
        f'    MCM.SetModSettingInt("{MOD}", "iCam7Look74:WOF", bank)',
        "    SelectLook8()",
        "EndFunction", "",
        "Function Signature74() Global",
        f'    MCM.SetModSettingInt("{MOD}", "iCam7Look74:WOF", 7)',
        "    SelectLook8()",
        "EndFunction", "",
        "Function StopBones74() Global",
        f'    MCM.SetModSettingInt("{MOD}", "iCam7BonePreset:WOF", 0)',
        "    MCM.RefreshMenu()",
        "EndFunction", "",
    ]
    for i in CAMERA_PAGES:
        keys = [c["id"].split(":")[0] for c in pages[i-1]["content"] if "id" in c]
        for save in (True, False):
            src.append(f"Function {'CopyOut' if save else 'CopyIn'}74Page{i}() Global")
            for key in keys:
                kind = TYPES[key[0]]
                backup = stored_camera(key)
                source, dest = (key, backup) if save else (backup, key)
                src.append(f'    MCM.SetModSetting{kind}("{MOD}", "{dest}:WOF", '
                           f'MCM.GetModSetting{kind}("{MOD}", "{source}:WOF"))')
            src += ["EndFunction", ""]
    src += [
        "Function SaveCamera74() Global",
        f'    MCM.SetModSettingBool("{MOD}", "bStore74Complete:WOF", false)',
        *(f"    CopyOut74Page{i}()" for i in CAMERA_PAGES),
        f'    MCM.SetModSettingBool("{MOD}", "bStore74HasGun75:WOF", true)',
        f'    MCM.SetModSettingBool("{MOD}", "bStore74Complete:WOF", true)',
        '    Signal("bStore74Edge:WOF")',
        "EndFunction", "",
        "Function RestoreCamera74() Global",
        f'    if MCM.GetModSettingBool("{MOD}", "bStore74Complete:WOF")',
        *(f"        CopyIn74Page{i}()" for i in CAMERA_PAGES),
        f'        if !MCM.GetModSettingBool("{MOD}", "bStore74HasGun75:WOF")',
        f'            MCM.SetModSettingInt("{MOD}", "iCam7GunPreset:WOF", 7)',
        "        endif",
        '        Signal("bStore74Edge:WOF")',
        "    endif",
        "EndFunction", "",
        "Function DefaultsCamera74() Global",
        *(f"    Defaults{i}()" for i in CAMERA_PAGES),
        '    Signal("bReset22:WOF")',
        "EndFunction", "",
    ]
    return src


def share_keys():
    fields = [item["key"] for item in json.loads(SHARE_SCHEMA.read_text(encoding="utf-8-sig"))]
    if not fields or len(fields) != len(set(fields)) or set(fields)-set(defaults()):
        raise ValueError("Invalid MCM preset field list")
    if set(fields).intersection(SHARE_FIELDS):
        raise ValueError("Preset controls cannot be imported")
    return fields


def share_actions():
    """Generate side-effect-free reads followed by one checked transaction.

    MCM's own store is authoritative. Only portable fields cross the bridge.
    Generating fixed batches avoids file parsing in Papyrus, a large array,
    and name concatenation in the hot path. The native side never writes an
    MCM value or releases the before-image until End.
    """
    out = []
    def getter(k):
        return f'MCM.GetModSetting{TYPES[k[0]]}("{MOD}", "{k}:WOF")'

    def setter(k, v):
        return f'MCM.SetModSetting{TYPES[k[0]]}("{MOD}", "{k}:WOF", {v})'

    def function(name, body, *, result="", params=""):
        out.extend([f"{result}Function {name}({params}) Global",
                    *("    "+line for line in body), "EndFunction", ""])

    def real(k):
        return f"({getter(k)} as Int) as Float" if k[0]=="b" else getter(k) + (" as Float" if k[0]=="i" else "")

    fields = share_keys()
    for action in ("Put", "Apply", "Check"):
        calls = []
        for first in range(0, len(fields), 16):
            fn = f"Share{action}8Batch{first//16}"
            body = ["Bool ok = true"]
            if action == "Apply":
                body.append("Float target")
            for k in fields[first:first+16]:
                if action == "Apply":
                    converted = dict(b="(target as Int) as Bool",i="target as Int",f="target")[k[0]]
                    body += [f'target = WOFShare.Read(tx, "{k}")',
                             "if target == -999999.0", "    ok = false",
                             f"elseif target != {real(k)}", "    "+setter(k, converted), "endif"]
                else:
                    body += [f'if !WOFShare.{action}(tx, "{k}", {real(k)})', "    ok = false", "endif"]
            function(fn, [*body, "return ok"], result="Bool ", params="Int tx")
            calls += [f"if !{fn}(tx)", "    ok = false", "endif"]
        function(f"Share{action}8", ["Bool ok = true", *calls, "return ok"],
                 result="Bool ", params="Int tx")

    function("ClearDelete8", [setter("iShareDelete8", 0), "MCM.RefreshMenu()"])
    function("ShareRun8", [
        "Int op = code % 100",
        "if op == 6",
        f'    Int confirm = {getter("iShareDelete8")}',
        "    ClearDelete8()",
        "    if confirm != slot",
        '        if code > 100',
        '            Debug.MessageBox("WOF - Enter the selected slot number to confirm deletion.")',
        '        else',
        '            Debug.MessageBox("WOF - 삭제할 슬롯 번호를 먼저 확인하세요.")',
        '        endif',
        '        return',
        "    endif",
        "endif",
        "Int tx = WOFShare.Begin(code, slot, scope)",
        "if tx > 0",
        "    Bool ok = SharePut8(tx)",
        "    if op == 2 || op == 7",
        '        if !WOFShare.Name(tx, '+", ".join(getter(k) for k in SHARE_FIELDS[4:])+')',
        "            ok = false",
        "        endif",
        "    endif",
        "    if ok",
        "        if WOFShare.Prepare(tx) == 1",
        "            ok = ShareApply8(tx)",
        "            if !ShareCheck8(tx)",
        "                ok = false",
        "            endif",
        "            if !ok",
        "                ShareApply8(-tx)",
        "            endif",
        "            MCM.RefreshMenu()",
        "        endif",
        "    endif",
        "    String result = WOFShare.End(tx, ok)",
        "    Debug.MessageBox(result)",
        "elseif code > 100",
        '    Debug.MessageBox("WOF - Preset service unavailable or busy. Check the DLL or try again.")',
        "else",
        '    Debug.MessageBox("WOF - 프리셋 기능이 준비되지 않았습니다. 잠시 후 다시 시도하거나 DLL 설치를 확인하세요.")',
        "endif",
    ], params="Int code, Int slot, Int scope")
    for lang, offset in (("KO", 0), ("EN", 100)):
        for page, name in enumerate(("List", "Community")):
            function(name+lang, [f"Debug.MessageBox(WOFShare.ListSlots({offset+page}))"])
        for name, op in (("Author",1),("Part",1),("Save",2),("Load",3),("Import",4),("Duplicate",5),
                         ("Delete",6),("Export",7),("Undo",8),("Original",9),("PreviewAuthor",10),
                         ("PreviewUser",11),("PreviewCommunity",12),("Status",13)):
            slot = getter("iShareCommunity8" if op in (4,12) else "iShareSlot8")
            scope = getter("iShareCategory8") if name == "Part" or op in (3,4,10,11,12) else "0"
            function(name+lang,[f"ShareRun8({op+offset}, {slot}, {scope})"])
    return out


def papyrus():
    # MCM has an in-memory setting store. Use its setters, never rewrite the
    # user file from another thread. Each action flips one command bit last.
    values = defaults()
    source = [
        f"Scriptname {SCRIPT} Hidden",
        "",
        "Function SelectCustom() Global",
        f'    if MCM.GetModSettingInt("{MOD}", "iPreset:WOF") != 3',
        f'        MCM.SetModSettingInt("{MOD}", "iPreset:WOF", 3)',
        "    endif",
        "EndFunction",
        "",
        "Function SelectSlideCustom() Global",
        f'    if MCM.GetModSettingInt("{MOD}", "iSlidePreset:WOF") != 4',
        f'        MCM.SetModSettingInt("{MOD}", "iSlidePreset:WOF", 4)',
        "        MCM.RefreshMenu()",
        "    endif",
        "EndFunction",
        "",
        "Function DisarmTrial() Global",
        f'    MCM.SetModSettingBool("{MOD}", "bMotionTrial:WOF", false)',
        f'    MCM.SetModSettingBool("{MOD}", "bMotionPaused:WOF", false)',
        "EndFunction",
        "",
        "Function SelectMotion() Global",
        f'    MCM.SetModSettingBool("{MOD}", "bLabCustom:WOF", false)',
        f'    MCM.SetModSettingBool("{MOD}", "bLabIndependent:WOF", false)',
        f'    MCM.SetModSettingBool("{MOD}", "bLabCycle:WOF", false)',
        "    DisarmTrial()",
        f'    if MCM.GetModSettingInt("{MOD}", "iBodyMode63:WOF") == 2',
        f'        MCM.SetModSettingBool("{MOD}", "bWeaponWeight:WOF", true)',
        "    endif",
        "    MCM.RefreshMenu()",
        "EndFunction",
        "",
        "Function SelectBodyCustom() Global",
        f'    if MCM.GetModSettingInt("{MOD}", "iBodyMode63:WOF") != 4',
        f'        MCM.SetModSettingInt("{MOD}", "iBodyMode63:WOF", 4)',
        "    endif",
        "    SelectMotion()",
        "EndFunction",
        "",
        "Function StartDemo() Global",
        f'    MCM.SetModSettingInt("{MOD}", "iLabCommand:WOF", 0)',
        "    DisarmTrial()",
        f'    MCM.SetModSettingInt("{MOD}", "iDemoSerial:WOF", (MCM.GetModSettingInt("{MOD}", "iDemoSerial:WOF") + 1) % 1000000)',
        "EndFunction",
        "",
        "Function StartTrial() Global",
        f'    if !MCM.GetModSettingBool("{MOD}", "bMotionEmergency:WOF")',
        f'        MCM.SetModSettingBool("{MOD}", "bMotionTrial:WOF", true)',
        f'        MCM.SetModSettingBool("{MOD}", "bMotionPaused:WOF", false)',
        f'        MCM.SetModSettingInt("{MOD}", "iTrialSerial:WOF", (MCM.GetModSettingInt("{MOD}", "iTrialSerial:WOF") + 1) % 1000000)',
        "        MCM.RefreshMenu()",
        "    endif",
        "EndFunction",
        "",
        "Function PauseTrial() Global",
        f'    if MCM.GetModSettingBool("{MOD}", "bMotionTrial:WOF")',
        '        Signal("bMotionPaused:WOF")',
        "    endif",
        "EndFunction",
        "",
        "Function StopTrial() Global",
        "    DisarmTrial()",
        "    MCM.RefreshMenu()",
        "EndFunction",
        "",
        "Function ReadStatus() Global",
        '    Signal("bMotionStatus:WOF")',
        "EndFunction",
        "",
        "Function ClearBoneRequests() Global",
        f'    MCM.SetModSettingInt("{MOD}", "iBodyMode63:WOF", 0)',
        "    StopTrial()",
        "EndFunction",
        "",
        "Function EmergencyStop() Global",
        f'    MCM.SetModSettingBool("{MOD}", "bMotionEmergency:WOF", true)',
        "    ClearBoneRequests()",
        "EndFunction",
        "",
        "Function Signal(string key) Global",
        f'    MCM.SetModSettingBool("{MOD}", key, !MCM.GetModSettingBool("{MOD}", key))',
        "    MCM.RefreshMenu()",
        "EndFunction",
        "",
        "Function Reload() Global",
        '    Signal("bReload:WOF")',
        "EndFunction",
        "",
    ]
    # A single MCM setter commits the action and its sequence number together.
    for action_id, fn in enumerate(("CheckMovement", "ClearOwnedSlide", "CheckSprint",
                                    "SaveOwnership", "ClearOwnedMovement"), 1):
        source.extend([
            f"Function {fn}() Global",
            f'    int serial = MCM.GetModSettingInt("{MOD}", "iOwnershipCommand:WOF")',
            f'    MCM.SetModSettingInt("{MOD}", "iOwnershipCommand:WOF", (serial - (serial % 10) + {10 + action_id}) % 1000000)',
            "    MCM.RefreshMenu()",
            "EndFunction",
            "",
        ])
    # A single persisted setting commits both serial and action. Each fresh
    # DLL instance snapshots it without replaying the previous command.
    for choice, name in enumerate(("A", "B", "C", "All", "Cancel", "Compare", "Framing"), 1):
        source.extend([
            f"Function CameraProof{name}() Global",
            f'    int serial = MCM.GetModSettingInt("{MOD}", "iCam7Command:WOF")',
            f'    MCM.SetModSettingInt("{MOD}", "iCam7Command:WOF", (serial - (serial % 10) + {10 + choice}) % 1000000)',
            "    MCM.RefreshMenu()",
            "EndFunction",
            "",
        ])
    source.extend([
        "Function StopCamera7() Global",
        f'    MCM.SetModSettingBool("{MOD}", "bCam7Enable:WOF", false)',
        "    CameraProofCancel()",
        "EndFunction", "",
        "Function CustomCamera7() Global",
        f'    MCM.SetModSettingInt("{MOD}", "iCam7Preset:WOF", 6)',
        "    MCM.RefreshMenu()",
        "EndFunction", ""
    ])
    for window, _, _ in BUFFER_PRESETS:
        source.extend([
            f"Function SprintWindow{window}() Global",
            f'    MCM.SetModSettingInt("{MOD}", "iSprintBufferMs:WOF", {window})',
            f'    MCM.SetModSettingInt("{MOD}", "iTacticalBufferMs:WOF", {window})',
            f'    MCM.SetModSettingBool("{MOD}", "bSprintBuffer:WOF", {str(bool(window)).lower()})',
            "    MCM.RefreshMenu()",
            "EndFunction",
            "",
        ])
    source += lab.script()
    pages = menu("en")["pages"]
    source += camera_actions(pages)
    source += share_actions()
    for i, page in enumerate(pages, 1):
        source.append(f"Function Defaults{i}() Global")
        if i == 13:
            source.append(f'    MCM.SetModSettingBool("{MOD}", "bLabCustom:WOF", false)')
            source.append(f'    MCM.SetModSettingInt("{MOD}", "iLabApplied:WOF", 430)')
        if i in (11, 12):
            source.append("    DisarmTrial()")
        for control in page["content"]:
            if "id" not in control:
                continue
            key = control["id"].split(":")[0]
            value = values[key]
            if key.startswith("b"):
                value = {"0": "false", "1": "true"}[value]
            if key.startswith("s"):
                value = '""'
            source.append(f'    MCM.SetModSetting{TYPES[key[0]]}("{MOD}", "{key}:WOF", {value})')
        source += [
            "EndFunction",
            "",
            f"Function Reset{i}() Global",
            f"    Defaults{i}()",
            f'    Signal("bReset{i}:WOF")',
            "EndFunction",
            "",
        ]
    source.append("Function ResetAll() Global")
    source.extend(f"    Defaults{i}()" for i in range(1, len(pages) + 1))
    source += ['    Signal("bResetAll:WOF")', "EndFunction", ""]
    return "\n".join(source)


def serialized(language):
    return (json.dumps(menu(language), ensure_ascii=False, indent=2) + "\n").encode("utf-8")


def compile_script(compiler, mcm_source, flags, script):
    # Build when changing defaults or actions. Release packaging only needs
    # our checked-in PEX. Do not copy the player's MCM files into the mod.
    with TemporaryDirectory() as td:
        path = Path(td)
        (path / "out").mkdir()
        (path / SOURCE.name).write_bytes(SOURCE.read_bytes())
        (path / SHARE_SOURCE.name).write_bytes(SHARE_SOURCE.read_bytes())
        # The game's Debug.MessageBox is marked DebugOnly. Caprica -r would
        # silently remove feedback. End() is separate from feedback.
        subprocess.run([
            str(compiler.resolve()), f"{script}.psc", "--ignorecwd", "-g", "fallout4",
            "-i", str(mcm_source.resolve().parent), "-i", str(flags.resolve().parent),
            "-i", ".", "-f", str(flags.resolve()),
            "-o", "out", "--final", "--enable-debug-info=0", "--all-warnings-as-errors",
        ], cwd=path, check=True)
        output = PEX.with_name(script+".pex")
        data = (path / "out" / output.name).read_bytes()
        # Remove the source path, account and workstation from the PEX
        # metadata. Leave all compiled records and bytecode unchanged.
        if data[:4] != bytes.fromhex("de c0 57 fa") or int.from_bytes(data[6:8], "little") != 2:
            raise ValueError("Unexpected Fallout 4 PEX header")
        pos = 16
        for _ in range(3):
            pos += 2 + int.from_bytes(data[pos:pos+2], "little")
        if not 22 <= pos < len(data) or script.encode() not in data[pos:]:
            raise ValueError("Unexpected PEX string table")
        header = bytearray(data[:16])
        for field in (f"{script}.psc".encode(), b"WOF", b"WOF"):
            header.extend(len(field).to_bytes(2, "little"))
            header.extend(field)
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(header + data[pos:])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--caprica", type=Path)
    parser.add_argument("--mcm-source", type=Path)
    parser.add_argument("--flags", type=Path)
    parser.add_argument("--dump-source", action="store_true")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    if args.dump_source:
        print(papyrus(), end="")
        return
    if args.check:
        if SOURCE.read_text(encoding="utf-8") != papyrus():
            raise SystemExit("Stale Papyrus source")
    elif not SOURCE.exists() or SOURCE.read_text(encoding="utf-8") != papyrus():
        SOURCE.write_bytes(papyrus().encode("utf-8"))
    if args.caprica or args.mcm_source or args.flags:
        if not (args.caprica and args.mcm_source and args.flags) or args.check:
            parser.error("Compile with --caprica --mcm-source --flags and omit --check.")
        for script in (SHARE_SOURCE.stem, SCRIPT):
            compile_script(args.caprica, args.mcm_source, args.flags, script)
    for language, root in (("ko", KO), ("en", EN)):
        path = root / CONFIG / "config.json"
        data = serialized(language)
        if args.check:
            if path.read_bytes().replace(b"\r\n", b"\n") != data:
                raise SystemExit(f"Stale menu {path}")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        print(language, len(menu(language)["pages"]), "pages", len(data), "bytes")
    if not PEX.is_file() or not SHARE_PEX.is_file():
        raise SystemExit("Missing PEX. Compile with --caprica --mcm-source --flags.")


if __name__ == "__main__":
    main()
