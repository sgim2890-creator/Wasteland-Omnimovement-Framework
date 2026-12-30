# WOF 1.0.0 • Troubleshooting / 문제 해결

## English

Close the game before changing files. Back up your profile, settings and saves. Change one variable at a time in a test profile.

| Symptom | First checks |
|---|---|
| No WOF menu or log | Launch F4SE through MO2. Verify Steam 1.11.240.0, F4SE 0.7.9 and the matching Address Library. Inspect Documents → My Games → Fallout4 → F4SE → f4se.log for a successful WastelandOmnimovement.dll load. Check the enabled mod and overwrite in the MO2 Data tab. |
| Menu present, settings fail | Confirm WOF 1.0 provides both `Scripts/WOFSettings.pex` and `Scripts/WOFShare.pex`, plus one matching MCM translation. Check write access to `MCM/Settings/WastelandOmnimovement.ini`. Close the menu, allow a normal gameplay update and verify the applied value. Preserve old personal settings before testing defaults. |
| Preset import rejected | Use a WOF export with supported schema and valid values. Check the preset directories under Documents → My Games → Fallout4 → F4SE → WOF → Presets. Back up Previous.json before another change. Follow PRESET_GUIDE.md for scope and recovery. Never install a shared preset as a DLL or script. |
| Missing body motion or sliding | Check the exact local graph pair and rule in COMPATIBILITY.md. Confirm no loose skeleton.hkx overrides the game skeleton. Verify the original MWB and ZK DLLs and slide clip, then check the current WOF session for `recognized=1`, `pair=1`, `ZK=1 idleBindings=1 lowerPair=1`. Rebuild only from supported originals. |
| Sprint or slide refused | Check AP, ground contact, movement input, third person, weapon transitions and external actions. Test in open space after a sustained sprint. Keep C separate from crouch and other mod actions. Review the rejection reason before resetting anything. |
| Camera unexpectedly absent | Test third person on foot outside menus and special cameras. Check enabled composition and motion strength separately. Compare with other on-foot camera writers disabled in the test profile. Confirm MWB third-person sprint FOV is off. Engine collision and aiming guards may limit offsets. |
| Graph builder refuses input | Use Python 3.11 or later. Select the original loose MWB and ZK directories and the game folder containing Data. Use a new output directory outside the originals. Check hashes rather than forcing a rebuild. |

**If the game crashes**, preserve the current session before restarting. Collect the F4SE log, matching WOF session and crash log, and renderer log if available. Record the last action, profile, runtime and exact versions. A loaded DLL alone does not establish cause. Remove names, account paths and private metadata from shared excerpts. For rollback use INSTALLATION.md and restore matching files together.

## 한국어

파일 변경 전 게임을 종료하고 프로필, 설정, 세이브를 백업합니다. 시험용 프로필에서 한 번에 한 항목만 바꾸세요.

| 증상 | 우선 점검 |
|---|---|
| 메뉴나 로그가 없음 | MO2에서 F4SE로 실행하세요. Steam 1.11.240.0, F4SE 0.7.9 및 일치하는 Address Library를 확인합니다. 문서 → My Games → Fallout4 → F4SE → f4se.log에서 WastelandOmnimovement.dll 로드 결과를 확인하고 MO2 데이터 탭과 overwrite를 대조합니다. |
| 메뉴만 보이고 설정 적용 실패 | WOF 1.0의 WOFSettings.pex와 WOFShare.pex, 일치하는 MCM 언어 파일 한 벌이 우선인지 확인합니다. `MCM/Settings/WastelandOmnimovement.ini` 쓰기 권한을 확인하고 메뉴를 닫아 일반 플레이가 재개된 후 값을 다시 봅니다. 기본값 시험 전 개인 설정을 백업하세요. |
| 프리셋 가져오기 실패 | 지원 형식과 값 범위에 맞는 WOF 내보내기 파일을 사용합니다. 문서 → My Games → Fallout4 → F4SE → WOF → Presets 폴더와 쓰기 권한을 확인합니다. 다음 적용 전 Previous.json을 백업하세요. 적용 범위와 복구 방법은 PRESET_GUIDE.md에 있습니다. 공유 프리셋은 DLL이나 스크립트로 설치하지 않습니다. |
| 신체 동작 또는 슬라이딩 누락 | COMPATIBILITY.md의 로컬 그래프 두 개와 규칙, 별도 skeleton.hkx 유무, 원본 MWB 및 ZK DLL과 슬라이드 파일을 확인합니다. 최신 WOF 로그의 `recognized=1`, `pair=1`, `ZK=1 idleBindings=1 lowerPair=1`을 점검합니다. 지원하는 원본에서만 재생성하세요. |
| 질주·슬라이딩 거부 | AP, 지면 접촉, 방향 입력, 3인칭, 무기 전환, 외부 동작을 점검합니다. 탁 트인 곳에서 질주를 유지한 뒤 시험하세요. C 키를 앉기나 다른 모드 조작과 구분하고 초기화 전에 거부 사유를 확인합니다. |
| 카메라 변화가 없음 | 메뉴·특수 시점에서 벗어나 도보 3인칭에서 시험합니다. 구도 활성화와 연출 강도를 각각 확인하세요. 시험 프로필에서 도보 카메라를 함께 제어하는 모드를 분리 비교하고 MWB의 3인칭 질주 화각을 끕니다. 엔진 충돌과 조준 보호 때문에 이동량이 제한될 수 있습니다. |
| 그래프 생성 거부 | Python 3.11 이상에서 원본 MWB·ZK 폴더와 Data가 있는 게임 폴더를 선택합니다. 출력은 원본 바깥의 새 폴더로 지정하세요. 검사를 우회하지 말고 해시를 확인하세요. |

**강제 종료가 발생하면** 재실행 전에 해당 세션을 보존하세요. F4SE, 같은 실행의 WOF 로그와 충돌 기록, 가능한 경우 렌더러 로그를 확보합니다. 직전 동작과 프로필, 정확한 버전을 기록하세요. DLL이 로드됐다는 사실만으로 원인을 특정할 수 없습니다. 공유 전 사용자명과 개인 경로, 민감한 메타데이터를 제거합니다. 복구 시 INSTALLATION.md에 따라 서로 맞는 파일을 함께 되돌리세요.
