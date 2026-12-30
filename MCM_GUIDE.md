# WOF 1.0.0 · MCM

## 한국어

### 처음 적용할 때

1. 게임의 모드 설정 메뉴에서 **WOF - Omnimovement**를 엽니다. 첫 화면이나 **01. 프리셋 및 기본 설정**에서 **현재 설정 확인**을 누릅니다. 표시되는 결과는 공유 가능한 플레이 설정을 제작자 설정과 비교한 결과입니다. 실제 화면이나 엔진 출력을 측정하는 기능은 아닙니다.
2. 기존 설정을 보관하려면 01에서 **저장 목록 새로고침**을 누릅니다. 빈 사용자 슬롯을 골라 **현재 설정 저장**을 누르고 완료 안내를 확인합니다.
3. **제작자 설정**으로 rtg의 전체 플레이 설정을 적용합니다. 이 버튼은 적용 범위 선택과 관계없이 전체를 불러옵니다. 일부만 시험하려면 01에서 **적용할 항목**을 정하고 **제작자 설정 미리보기**를 확인한 뒤 **제작자 설정 선택 적용**을 누릅니다.
4. 완료 안내가 나온 뒤 메뉴를 닫습니다. 질주나 슬라이딩 중인 경우 안전한 전환 시점까지 실제 적용이 지연될 수 있습니다. 설정 비교에는 기능키나 게임 재시작이 필요하지 않습니다.
5. 원하는 결과가 아니면 **적용 전 설정 복원**을 누릅니다. 장기간 보관한 값을 불러오려면 01에서 슬롯과 범위를 지정하고 **사용자 설정 불러오기**를 누릅니다.

기존 MCM 값이 있으면 새 설치의 기본값과 다를 수 있습니다. 한국어 메뉴와 영어 메뉴는 같은 설정을 사용합니다. 툴팁의 기본값은 새로 설치했을 때의 값입니다. 슬라이더 설명 끝의 대괄호는 최소·최대 범위입니다. 단위가 ms인 값은 커질수록 시간이 길어집니다. 강도는 개별 안전 한도에 걸리면 설정값보다 적게 반영될 수 있습니다.

### 페이지 안내

| 페이지 | 기능과 조절 방법 |
|---|---|
| 01 | 사용자 슬롯, 제작자 설정, 미리보기, 공유, 복원, 전체 활성화와 이동 프리셋. 새 프로필은 Full COD와 UnifiedGraph를 사용합니다. |
| 02–03 | 이동 속도와 방향별 배율. 02의 속도 슬라이더를 바꾸면 사용자 지정으로 전환됩니다. 후방만 늦추려면 03에서 후방 배율을 낮춥니다. |
| 04–08 | 전술 질주, 관성, 자세, AP와 호환성. 05에서 가속 시간을 늘리면 최고 속도에 더 늦게 도달합니다. AP 고갈 후 동작은 07에서 정합니다. |
| 09–10 | 로그와 슬라이딩. 지상에서 질주 중 C를 누르세요. 10의 슬라이딩 키는 VK 67이 C, 0이 미지정입니다. ZK 웅크리기와 겹치지 않게 지정하세요. 거리·시간을 바꾸면 사용자 지정으로 전환됩니다. |
| 11–14 | 신체 관성, 실험, 이동 제어권. 13의 Signature 430%와 Stage E는 카메라 강도와 독립적입니다. 14의 입력 보존 시간은 재진입 대기의 상한입니다. 바로 가능한 질주에는 지연을 더하지 않습니다. |
| 15–18 | 카메라 동적 강도, 정지 검증, 이동 리듬, 전투와 슬라이딩 반응. 과하면 15에서 500%를 낮추고, 흔들림만 줄이려면 17에서 보행 진폭을 낮추세요. |
| 19–22 | 기본 구도, 조준 구도, 투영 진단, 영상 프리셋. 22에서 계열을 선택하면 19의 구도도 맞춰집니다. 이후 19에서 구도만 다시 바꿀 수 있습니다. 조준 거리와 최소 거리는 20에서 별도 조절합니다. |
| 23–25 | 미세 움직임, 무기 무게와 관절 카메라. 24에서 관절을 끄면 신체 관성은 유지됩니다. A 기본 구도, B 동적 효과, C 관절, D 두 효과를 같은 구도로 비교합니다. C·D에서는 관절 프리셋도 켜세요. |
| 26–27 | 사격 충격과 무기 종류별 배율. 26에서 전체 충격을 낮추거나 27에서 특정 종류만 조절합니다. 수동 무기 지정은 교체 후 자동으로 돌리세요. Roll 계산 미리보기는 실제 화면 회전을 보장하지 않습니다. |

### 복원과 문제 해결

- **적용 전 설정 복원**은 직전 프리셋 적용 전의 플레이 값을 불러옵니다. 수동으로 움직인 슬라이더마다 이전 값이 저장되지는 않습니다.
- **이전 기본값 불러오기**는 제작자 조정 이전의 플레이 기본값을 적용합니다. **이 페이지 초기화**와 **모든 페이지 초기화**는 새 설치의 메뉴 기본값을 사용합니다. 전체 초기화 시 개인 단축키와 진단 등도 초기화되므로 구분해서 사용하세요.
- **현재 설정 확인**이 사용자 설정으로 표시된다면 01에서 적용 범위를 골라 **제작자 설정 미리보기**로 차이를 확인합니다. 별도 슬롯 저장 및 배포 방법은 [프리셋 안내](PRESET_GUIDE.md)에 있습니다.
- 버튼이 반응하지 않으면 MCM, F4SE, WOF DLL과 아래의 두 PEX가 모두 같은 설치에서 로드되는지 확인합니다. 버전 교체는 게임이 종료된 상태에서 진행하세요. 적용 실패 시 먼저 슬롯과 파일을 확인하고, 복원본을 다른 프리셋으로 덮어쓰기 전에 보관하세요.

## English

### First run

1. In Mod Configuration, open **WOF - Omnimovement**. Choose **Current preset status** on the home screen or **01. Presets and general**. It compares portable menu values with the author's tuning. It cannot verify the final camera image or engine output.
2. To keep existing values, choose **Refresh user list** on page 01, select an empty slot and press **Save current settings**. Wait for confirmation.
3. **Author's Preset** applies rtg's entire gameplay preset regardless of the selected scope. For a partial change select **Apply scope**, choose **Preview author's preset**, then **Load author's preset by scope**.
4. Wait for confirmation and close the menu. Active movement can defer the runtime change until a safe transition. No hotkey or game restart is needed to compare settings.
5. Choose **Restore previous settings** to undo the last preset change. For a saved configuration, choose the slot, scope and **Load user preset** on page 01.

Existing MCM overrides can differ from fresh-install defaults. English and Korean use the same settings store. Tooltips show fresh-install values and slider bounds in brackets. Higher millisecond values extend the corresponding interval. Safety caps can limit the effect of high gains.

### Page map

| Pages | What to adjust |
|---|---|
| 01 | Presets, previews, sharing, undo, master switch and movement choices. Fresh profiles use Full COD and UnifiedGraph. |
| 02–03 | Speed targets and directional multipliers. Editing a speed on 02 switches to Custom. Reduce the rear multiplier on 03 to slow only backward motion. |
| 04–08 | Tactical sprint, inertia, animation, AP and compatibility. A longer acceleration time on 05 takes longer to reach top speed. Page 07 sets the policy after AP exhaustion. |
| 09–10 | Diagnostics and sliding. Tap C during a grounded sprint. Page 10 uses VK 67 for C or 0 to unbind. Keep this key separate from ZK crouch. Editing distance or timing switches to Custom. |
| 11–14 | Body motion, experiments and movement ownership. Signature 430% and Stage E on 13 are independent of camera gain. The buffer on 14 limits how long reentry can wait. An eligible sprint starts immediately. |
| 15–18 | Motion strength, stationary proof, gait, combat and slides. Reduce 500% on 15 for less motion overall or reduce only gait on 17. |
| 19–22 | Composition, ADS, projection diagnostics and video profiles. Selecting a look on 22 also sets framing on 19. You can override framing separately afterward. Set ADS distance and minimum distance on 20. |
| 23–25 | Micro motion, weapon mass and bones. Turning bones off on 24 keeps body motion unchanged. Compare A framing, B dynamics, C bones and D both with the same framing. Enable a bone preset for C or D. |
| 26–27 | Gunplay. Reduce total impulse on 26 or a class on 27. Return a manual override to Auto after switching weapons. Roll preview does not confirm visible rotation. |

### Recovery

- **Restore previous settings** recalls the gameplay values before the last preset change. Manual slider edits have no individual undo history.
- **Load original defaults** recalls gameplay values from before the author's tuning. Page and full reset buttons use fresh-install menu defaults. Full reset also changes private settings such as hotkeys and diagnostics.
- If status says Custom, choose a scope and preview the author's preset to narrow down the differences. See the [preset guide](PRESET_GUIDE.md) to keep or share a slot.
- If buttons do not respond, check MCM, F4SE, the matching WOF DLL and both compiled scripts below. Exit the game before replacing installed files. If an operation fails, preserve the recovery file before applying another preset.

## 소스 빌드 · Building from source

플레이어는 컴파일할 필요가 없습니다. 아래 명령은 소스 트리에서 실행합니다. 세 변수에 각각 Caprica, MCM 소스, Fallout 4 플래그 파일의 경로를 설정하세요. 플래그 파일의 폴더에 게임의 Debug.psc를 포함한 컴파일용 스크립트가 필요합니다.

Players can use the compiled scripts directly. From the source root, set the three environment variables to Caprica, the MCM source file and the Fallout 4 flag file. The flag file's directory must include the game's Papyrus imports, including Debug.psc.

```powershell
python -B -X utf8 tools/generate_mcm.py --caprica "$env:CAPRICA_EXE" --mcm-source "$env:MCM_PSC" --flags "$env:FO4_PAPYRUS_FLAGS"
python -B -X utf8 tools/generate_mcm.py --check
python -B -X utf8 tests/test_mcm.py
```

생성 파일은 `mcm/Scripts/WOFSettings.pex`, `mcm/Scripts/WOFShare.pex`와 두 언어의 메뉴입니다. 컴파일 옵션에 `-r`을 추가하면 게임의 Debug.MessageBox 안내가 사라집니다.

The generator produces both locales and the two scripts above. Keep the supplied compiler options. Caprica's `-r` removes calls to the game's Debug.MessageBox. The tests exercise compiled bytecode and simulated API responses. In-game menu rendering, disk persistence and scheduling still need a live test.
