# WOF 1.0.0 · Presets

## 한국어

### 저장과 적용

**01. 프리셋 및 기본 설정**에서 모든 작업을 수행할 수 있습니다. **저장 목록 새로고침**을 누르고 비어 있는 **사용자 슬롯**을 선택하세요. 슬롯은 1~10번입니다. 번호를 바꾸는 것만으로 설정이 적용되지는 않습니다.

1. 필요하면 공유 섹션에 이름, 작성자, 설명을 입력합니다. 비워 두면 슬롯 이름과 Player가 사용됩니다.
2. **현재 설정 저장**을 누릅니다. 선택한 슬롯에 파일이 있으면 교체됩니다. 원본을 남기려면 먼저 **사용자 슬롯 복제**로 첫 빈 슬롯에 복사하세요.
3. **적용할 항목**에서 전체 또는 한 분야를 선택합니다. **사용자 설정 미리보기**에서 변경 개수와 대표 항목의 현재 값 및 적용 예정 값을 확인합니다. 숫자는 내부 설정값이므로 드롭다운의 첫 번째 항목은 0일 수 있습니다.
4. **사용자 설정 불러오기**를 누르고 결과 안내를 기다립니다. 메뉴를 닫으면 WOF가 안전한 이동 전환 시점에 반영합니다. 적용 중에 다른 프리셋 버튼을 연속으로 누르지 마세요.

**제작자 설정**은 전체 플레이 설정을 적용합니다. 한 부분만 바꾸려면 **제작자 설정 선택 적용**을 사용합니다. 저장과 내보내기는 선택한 범위와 관계없이 현재 플레이 설정 전체를 기록합니다. 단축키, 주요 안전장치, 진단, 임시 명령과 개인 백업은 공유 파일에서 제외됩니다.

**현재 설정 확인**은 공유 대상 값이 제작자 설정과 같은지 비교합니다. 다른 값이 있으면 사용자 설정으로 표시합니다. 슬롯 이름이나 실제 게임 화면을 판별하지는 않습니다.

### 공유 파일

- **현재 설정 내보내기**는 현재 MCM 값으로 선택한 슬롯 번호의 내보내기 파일을 만듭니다. 저장해 둔 슬롯 그대로를 공유하려면 해당 슬롯 전체를 불러온 뒤 내보내세요. 같은 번호로 다시 내보내면 기존 내보내기 파일이 교체됩니다.
- 공유할 때는 내보낸 JSON 한 파일만 전달하세요. 별명과 설명에는 공개해도 되는 내용만 적으세요. WOF는 파일을 네트워크로 전송하지 않습니다.
- 받은 JSON은 아래 두 Community 폴더 중 하나에 넣습니다. **커뮤니티 목록 새로고침**을 누르고 번호를 확인하세요. 두 폴더의 파일을 함께 정렬하므로 파일을 추가하거나 이름을 바꾸면 번호도 달라질 수 있습니다.
- **커뮤니티 번호**를 선택하고 **커뮤니티 설정 미리보기**에서 이름과 변경 범위를 확인한 뒤 **커뮤니티 설정 적용**을 누릅니다. 공유 파일에 없는 값은 유지됩니다. 마음에 들면 자신의 빈 슬롯에 저장하세요.
- **선택한 사용자 슬롯 삭제**는 사용자 슬롯 번호와 확인 번호가 같을 때만 동작합니다. 취소하려면 확인 번호를 0으로 바꾸세요. 현재 플레이 설정은 그대로 유지됩니다.

### 되돌리기

**적용 전 설정 복원**은 가장 최근에 프리셋으로 변경한 직전의 전체 플레이 값 한 벌을 불러옵니다. 부분 적용을 취소해도 백업 전체를 불러옵니다. 이 기능은 슬롯 파일의 덮어쓰기나 삭제를 취소하지 않습니다. 삭제한 프리셋을 복구하려면 다음 삭제 전에 Deleted.json을 별도 이름으로 Community 폴더에 복사해 불러온 뒤 다시 저장하세요. 중요한 설정은 별도 슬롯이나 외부 파일로 보관하세요.

실패 안내가 나오면 이름의 허용 문자와 길이, 파일 형식, 숫자 범위, 슬롯과 백업 폴더 쓰기 권한을 확인하세요. 이전 값이 필요하면 다음 프리셋을 적용하기 전에 Previous.json을 보관합니다. MCM이 기록한 값을 다시 읽어 확인하며 검증 실패 시 원래 값으로 복원을 시도합니다. 게임 강제 종료나 디스크 오류 후에는 복원 결과를 직접 확인하세요.

## English

### Save and load

Use **01. Presets and general**. Choose **Refresh user list** and select an empty **User slot** from 1 through 10. Selecting a number alone does not load anything.

1. Optionally enter a name, author and description in the sharing section. Blank name and author fields use the slot name and Player.
2. **Save current settings** replaces the selected slot. To keep an existing preset, use **Duplicate user slot** first. It copies the selected file to the first empty slot.
3. Choose all settings or one category under **Apply scope**. **Preview user preset** shows the number of changes and a selection of current and proposed values. Dropdowns use internal indices, often starting at 0.
4. Press **Load user preset**, wait for the result and close the menu. A movement already in progress can defer the runtime change until a safe transition. Wait for each action to finish before pressing another preset button.

**Author's Preset** applies the full gameplay preset. Use **Load author's preset by scope** for a single category. Saving and exporting always capture the entire portable set regardless of scope. Hotkeys, core safety controls, diagnostics, transient commands and personal backups stay local.

**Current preset status** compares the portable values with the author's settings. Any difference appears as Custom. The check cannot identify a slot by name or confirm the rendered game state.

### Share files

- **Export current settings** writes live MCM values to the export file for the selected slot number. To export a saved slot unchanged, load the entire slot first. Exporting the same number again replaces the previous export file.
- Share only the exported JSON. Keep real names and private details out of the metadata. WOF does not upload files.
- Place a received JSON in either Community directory below. **Refresh community list** and check the number. Files from both folders are sorted together. Adding or renaming a file can change the indices.
- Choose a **Community index**, check the name and changes with **Preview community preset**, then press **Apply community preset**. Missing fields retain their current values. Save to an empty user slot to keep your own copy.
- **Delete selected user slot** requires the confirmation number to match the selected slot. Set confirmation to 0 to cancel. Deleting a file keeps current gameplay values unchanged.

### Recover

**Restore previous settings** recalls one complete before-image of the most recent preset change, including when undoing a partial application. It does not undo a slot overwrite or deletion. To recover a deleted slot, copy Deleted.json to Community under a unique name before another deletion, preview, apply and save it. Keep a separate copy of important presets.

If an action fails, check metadata, file format, number ranges, available slots and write access. Preserve Previous.json before another application if you need a recovery copy. WOF checks MCM readback and attempts to restore the original values on a verification failure. Verify the result after a forced exit or disk failure.

## 경로 · Locations

`Documents`는 Windows의 현재 문서 폴더입니다. 관리자가 제공하는 가상 Data 경로에서는 파일 우선순위에 따라 실제 사용 파일이 달라질 수 있습니다.

`Documents` means the active Windows Documents known folder. In a mod manager, the virtual Data path follows file priority.

| 경로 · Path | 용도 · Purpose |
|---|---|
| `Documents/My Games/Fallout4/F4SE/WOF/Presets/User/Slot1.json` … `Slot10.json` | 사용자 슬롯 · User slots |
| `Documents/My Games/Fallout4/F4SE/WOF/Presets/Backup/Previous.json` | 적용 직전 값 · Before the last change |
| `Documents/My Games/Fallout4/F4SE/WOF/Presets/Backup/Deleted.json` | 최근 삭제한 슬롯 · Last deleted preset |
| `Documents/My Games/Fallout4/F4SE/WOF/Presets/Export/Slot1.json` … `Slot10.json` | 직접 공유할 파일 · Local exports |
| `Documents/My Games/Fallout4/F4SE/WOF/Presets/Community/` | 개인이 넣은 파일 · Personal imports |
| `Data/F4SE/Plugins/WOF/Presets/Community/` | 모드 관리자로 설치한 공유 파일 · Packaged community files |
| `Data/F4SE/Plugins/WOF/Presets/Official/` | 공식 예시 · Official examples |

Community는 파일 이름의 UTF-16 순서로 정렬한 첫 10개를 보여줍니다. 공식 예시 파일을 편집해도 DLL에 내장한 제작자 설정은 바뀌지 않습니다.

Community shows the first ten filenames in UTF-16 order. Editing an official example does not change the author's preset compiled into the DLL.

## 파일 형식 · Format

UTF-8 JSON의 최대 크기는 96 KiB입니다. 이름과 작성자는 각각 96바이트, 설명은 320바이트까지입니다. 메뉴에서는 한 줄로 입력하고 `/ \ : < >`는 제외하세요. 스키마 1에서는 아래 그룹에 숫자만 넣습니다. 스위치는 숫자 0과 1로 기록합니다. 임의 키, 중복 키, 잘못된 그룹, 허용 범위 밖의 값은 거부됩니다. 이전 스키마 0은 `settings` 안의 평면 키를 지원합니다.

Use UTF-8 JSON up to 96 KiB. Name and author each allow 96 bytes, description 320 bytes. In MCM use a single line and omit `/ \ : < >`. Schema 1 uses numeric values grouped under the names below. Switches use numeric 0 or 1. Unknown or duplicate keys, incorrect groups and out-of-range values are rejected. Legacy schema 0 accepts flat keys inside `settings`.

| 적용 범위 · Scope | JSON | 항목 수 · Fields |
|---|---|---:|
| 이동 · Movement | `movement` | 44 |
| 이동 관성 · Inertia | `inertia` | 19 |
| 슬라이딩 · Sliding | `sliding` | 46 |
| 신체 관성 · Body motion | `bodyMotion` | 66 |
| 카메라 구도 · Framing | `cameraComposition` | 21 |
| 카메라 연출 · Dynamics | `cameraDynamics` | 63 |
| 사격 · Gunplay | `gunplayCamera` | 25 |
| 조준 · ADS | `ads` | 10 |
| 무기 · Weapon mass | `weaponMass` | 18 |

부분 설정 예시 · Partial preset example

```json
{
  "schemaVersion": 1,
  "modVersion": "1.0.0",
  "presetName": "Quiet camera",
  "author": "Player",
  "description": "Disable the bone camera layer",
  "cameraDynamics": {
    "iCam7BonePreset": 0
  }
}
```
