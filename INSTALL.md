# WOF 1.0.0 • Installation / 설치

## English

Use a separate MO2 test profile. Close Fallout 4 and back up your saves, profile and any personal MCM and MWB settings. Keep the previous WOF installation disabled for rollback.

### Install the dependencies

1. Use **Fallout 4 Steam 1.11.240.0 x64**, **F4SE 0.7.9** and the matching **Address Library for F4SE Plugins** with `F4SE/Plugins/version-1-11-240-0.bin`. Install **Mod Configuration Menu** for this runtime. Launch through F4SE in MO2.
2. For the full third-person movement and body setup install **Modern Weapon Behavior 3.1.0** (MWB) and **ZK's Fluid Movement 1.4.0** (ZK) separately with their own prerequisites. Keep their plugins enabled. The local builder verifies the installed DLLs, loose assets and game skeleton. Version labels alone cannot identify a supported build.
3. Install `WOF-1.0.0-MO2.zip` as a separate mod with its F4SE, MCM and Scripts folders at the Data level. Enable only one WOF binary. The Source and SDK archives are for developers. The default menu is English. For Korean, enable the Korean MCM overlay after WOF. Use just one translation.

### Build your private third-person graph

The public package contains **no game or mod animations**. Full slide layering, pose controls and Stage E depend on a matching private graph. If you already have the verified E6.6 overlay, use the verification command below and keep one copy active. Otherwise use the source tools in `Tools/WOFGrapher`. Extract this folder separately if your manager did not retain it.

* Install Python 3.11 or later with the Windows Python launcher and Tk. No third-party Python packages are needed. Open `Start.cmd` in the tools folder. Choose the Fallout 4 folder containing Fallout4.exe, then the original MWB and ZK mod folders, each containing F4SE. Last, choose MO2's **mods** directory. The builder creates **WOF RC1 Local Graph** there after confirmation. It refuses to overwrite any existing folder.
* Alternatively, in PowerShell from the tools folder, replace the example paths with your own. The first command performs an in-memory check only. Use the second for a new build or the third for existing files.

```powershell
py -3 -B build_local.py --game "..\Fallout 4" --mwb "..\mods\Modern Weapon Behavior" --zk "..\mods\ZK Fluid Movement"
py -3 -B build_local.py --game "..\Fallout 4" --mwb "..\mods\Modern Weapon Behavior" --zk "..\mods\ZK Fluid Movement" --output "..\mods\WOF RC1 Local Graph"
py -3 -B build_local.py --verify "..\mods\WOF RC1 Local Graph"
```

* Refresh MO2, enable the new local mod and put it **below MWB** in the left pane so it wins the two behavior files. Keep MWB's other files active. This is a precise local extension of that MWB build, not a general conflict merge. Keep the generated files private. Never include them in a public archive.
* To match the tested sprint FOV, disable third-person sprint FOV in MWB. If editing an existing `F4SE/Plugins/MWB_Custom.ini`, preserve all other entries and set only `bEnabled=false` in `[ThirdPersonSprintFOV]`. Check the winning file in MO2, including overwrite.

### Check and reverse

In MO2's Data tab verify the providers listed in **COMPATIBILITY.md**. In third person use an open area, a weapon and sufficient AP. Check sprint start and stop, then slide, aim, stand and return to first person. Check the WOF MCM and retest after loading a save. If logging is on, inspect the current session in Documents under `My Games/Fallout4/F4SE/WOF`. Look for `recognized=1`, `pair=1` and `ZK=1 idleBindings=1 lowerPair=1`. They confirm resource checks. Confirm appearance and input in game.

To reverse, close the game. Disable WOF 1.0, its translation and its local graph together. Restore the old matched WOF and graph pair or let the original MWB files win. Restore your previous `MCM/Settings/WastelandOmnimovement.ini` and MWB preference if changed. The builder never edits your sources or saves. Handle any third-party changes using those authors' instructions.

## 한국어

MO2 시험 프로필에서 진행하세요. 게임을 종료한 뒤 세이브와 프로필, 사용 중인 MCM 및 MWB 설정을 백업하세요. 복구에 쓸 이전 WOF는 삭제 없이 비활성화합니다.

### 설치 순서

1. **Steam Fallout 4 1.11.240.0 x64**, **F4SE 0.7.9**, 해당 버전용 **Address Library for F4SE Plugins**와 **Mod Configuration Menu**를 준비합니다. `F4SE/Plugins/version-1-11-240-0.bin`을 확인하고 MO2에서 F4SE로 실행하세요.
2. 전체 3인칭 기능에는 **Modern Weapon Behavior 3.1.0**과 **ZK's Fluid Movement 1.4.0**을 각 모드의 선행 요구사항과 함께 설치합니다. 두 모드의 플러그인도 활성화합니다. 빌더는 버전 표기와 별개로 DLL, 그래프, 동작 파일 및 원본 골격을 검사합니다.
3. `WOF-1.0.0-MO2.zip`을 별도 모드로 설치합니다. Data 바로 아래에 F4SE, MCM, Scripts가 와야 합니다. WOF DLL은 하나만 활성화합니다. Source와 SDK는 개발용입니다. 기본 메뉴는 영어입니다. 한국어 MCM은 WOF 아래에 별도 번역 모드로 활성화하고 언어 파일은 한 종류만 사용하세요.

### 개인용 그래프 만들기

공개본에는 원본 애니메이션이 없습니다. 하체 슬라이딩, 질주 자세와 Stage E에는 호환 그래프가 필요합니다. 기존 E6.6 로컬 그래프가 있으면 위 명령의 `--verify`로 검사한 뒤 한 벌만 사용하세요. 새로 만드는 경우 `Tools/WOFGrapher`를 사용합니다. MO2가 도구 폴더를 보관하지 않았다면 압축 파일에서 따로 꺼내세요.

1. Windows용 Python 3.11 이상과 Python Launcher, Tk를 설치합니다. 추가 패키지는 필요 없습니다. 도구 폴더에서 `Start.cmd`를 실행합니다.
2. Fallout4.exe가 있는 게임 폴더, F4SE가 각각 들어 있는 MWB 원본 폴더와 ZK 원본 폴더를 차례대로 고릅니다. 마지막에는 MO2의 **mods 폴더 자체**를 선택합니다. 확인 후 그 아래에 **WOF RC1 Local Graph**를 생성합니다. 기존 폴더에는 덮어쓰지 않습니다.
3. 명령줄을 사용한다면 위 PowerShell 예시의 상대 경로를 본인 환경에 맞게 바꾸세요. 첫 줄은 파일 생성 없는 검사, 둘째는 새 폴더 생성, 셋째는 기존 그래프 검증입니다.
4. MO2를 새로 고친 뒤 왼쪽에서 새 그래프를 **MWB보다 아래**에 두고 활성화합니다. 두 행동 그래프 이외의 MWB 파일도 계속 사용해야 합니다. 이 도구는 특정 MWB 원본을 확장하며 임의의 그래프끼리 병합하지 않습니다. 생성 결과는 개인용으로만 보관하고 재배포하지 마세요.
5. 시험 환경과 동일한 질주 화각을 원하면 MWB의 3인칭 질주 화각을 끕니다. 기존 `F4SE/Plugins/MWB_Custom.ini`에서 직접 변경할 때는 `[ThirdPersonSprintFOV]`의 `bEnabled=false`만 바꾸세요. 다른 설정을 보존하고 overwrite까지 포함해 실제 우선 파일을 확인하세요.

### 검증과 복구

MO2 데이터 탭에서 **COMPATIBILITY.md**의 파일 제공자를 확인합니다. 탁 트인 곳에서 무기를 들고 AP가 충분한 상태로 질주와 정지, 슬라이딩, 조준, 기립, 1인칭 복귀를 확인하세요. MCM 설정과 세이브 로드 후 동작도 검사합니다. 로그를 켰다면 문서 폴더의 `My Games/Fallout4/F4SE/WOF`에서 최신 세션의 `recognized=1`, `pair=1`, `ZK=1 idleBindings=1 lowerPair=1`을 확인하세요. 이는 자원 검사 결과입니다. 화면과 조작은 인게임에서 따로 확인하세요.

복구할 때는 게임을 종료하고 WOF 1.0, 한국어 번역, 로컬 그래프를 함께 끕니다. 예전에 사용하던 WOF와 그에 맞는 그래프를 한 벌로 복원하거나 MWB 원본을 우선으로 되돌립니다. 변경했다면 `MCM/Settings/WastelandOmnimovement.ini`와 MWB 설정을 백업본으로 복구합니다. 빌더는 원본이나 세이브를 변경하지 않습니다. 외부 모드를 제거할 경우 해당 제작자의 지침도 확인하세요.
