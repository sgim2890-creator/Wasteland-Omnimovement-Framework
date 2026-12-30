# WOF 1.0.0 • Compatibility / 호환성

## English

The supported target is **Steam Fallout 4 1.11.240.0 x64 with F4SE 0.7.9**. WOF checks the host at load. Other versions, including 1.10.163, need separate verification and porting even when another mod supports them. The checks below identify the tested inputs. They cannot establish compatibility with every mod list.

### MO2 Data tab

| File relative to Data | Expected winner |
|---|---|
| `F4SE/Plugins/WastelandOmnimovement.dll`, `F4SE/Plugins/WastelandOmnimovement.ini`, `Scripts/WOFSettings.pex` | WOF 1.0 |
| `MCM/Config/WastelandOmnimovement/config.json` | WOF 1.0 or its matching translation |
| `MCM/Settings/WastelandOmnimovement.ini` | Personal settings, often MO2 overwrite |
| `F4SE/Plugins/mcm.dll` | Mod Configuration Menu |
| `F4SE/Plugins/version-1-11-240-0.bin` | Address Library |
| `F4SE/Plugins/MWB.dll` | Modern Weapon Behavior 3.1.0 |
| `F4SE/Plugins/ZKFluidMovement.dll` | ZK's Fluid Movement 1.4.0 |
| `Meshes/Actors/Character/Animations/ZKFluidMovement/Slide.hkx` | ZK original |
| `Meshes/Actors/Character/Behaviors/RaiderRootBehavior.hkx` | WOF RC1 Local Graph |
| `Meshes/Actors/Character/Behaviors/WeaponBehavior.hkx` | WOF RC1 Local Graph |
| `F4SE/Plugins/MWB/WOF5Slide.json` | WOF RC1 Local Graph |

### What can interfere

* Use MWB's **original mod directory** for the generator. A merged Data view may contain another mod's graph. Keep Modern Weapon Behavior.esp and ZKFluidMovement.esp installed according to their own instructions. The MWB Stimpak add-on is separate. The builder does not inspect plugin records or edit load order. WOF's own DLL does not require a WOF ESP.
* A loose `Meshes/Actors/Character/CharacterAssets/skeleton.hkx` prevents the verified Stage E path. The tool reads the original game skeleton from `Fallout4 - Animations.ba2`. A successful build cannot detect every runtime override. Do not mix one graph from another version with a file from this pair. Keep unrelated skeleton or behavior setups on a separate profile.
* The generated MWB rule replaces the third-person player slot `WPNJumpInPlaceFall` while `bWOF5SlideActive` is true, outside jump and swim. Another rule replacing that slot or a mod writing the same movement/animation state can interfere. Keep **C** (Windows virtual key 67) separate from crouch and ZK activation. Tactical sprint uses double tap by default. Personal hotkeys can override defaults. Optional direct hotkeys start off.
* WOF targets on-foot third person. Check first person, aiming, vehicles, special cameras, water, menu transitions and return to gameplay separately. Fusion Vehicles support is version-sensitive. WFS can take the free camera. Avoid concurrent on-foot camera or FOV writers. Leave MWB third-person sprint FOV off for the reference configuration. A separate renderer, frame generation, PrismaUI, WSP, WFS and vehicle mods are not prerequisites for WOF.
* Missing resources can leave the core plugin loaded while dependent motion or slide functions are unavailable. Confirm a fresh F4SE load, visible file winners and the graph checks in **INSTALLATION.md**. If a digest differs, stop and check editions instead of bypassing the check.

### Local asset policy

Obtain the game, MWB, ZK and their dependencies separately under the applicable terms. The helper reads local copies, builds two modified behavior files and creates WOF's rule. No original or generated HKX, MWB or ZK DLL, sound or clip belongs in a public WOF archive. Keep the generated overlay local. The helper conveys no third-party permissions.

## 한국어

지원 대상은 **Steam Fallout 4 1.11.240.0 x64와 F4SE 0.7.9**입니다. DLL이 로드 시 호스트를 확인합니다. 다른 모드가 1.10.163 등을 지원하더라도 WOF에는 별도의 포팅과 검증이 필요합니다. 위 표에서 왼쪽은 Data 기준 경로, 오른쪽은 MO2에서 최종 우선권을 가져야 할 모드입니다.

### 주요 충돌 사항

* 생성할 때는 여러 모드가 합쳐진 Data 대신 **MWB 원본 모드 폴더**를 선택하세요. Modern Weapon Behavior.esp와 ZKFluidMovement.esp는 각 제작자 지침에 따라 설치합니다. MWB의 Stimpak 추가 플러그인은 별개입니다. 빌더는 플러그인 레코드와 로드 순서를 건드리지 않습니다. WOF 본체에는 전용 ESP가 필요하지 않습니다.
* `Meshes/Actors/Character/CharacterAssets/skeleton.hkx`가 별도 파일로 존재하면 검증된 Stage E 경로가 차단됩니다. 빌더는 원본 `Fallout4 - Animations.ba2`에서 골격을 확인하며 다른 모드의 최종 우선순위는 게임에서 다시 확인해야 합니다. 두 행동 그래프에는 반드시 동일한 빌드의 짝을 사용하세요. 다른 골격이나 그래프 환경은 별도 프로필로 유지하세요.
* 생성된 MWB 규칙은 점프와 수영을 제외하고 3인칭 플레이어의 `bWOF5SlideActive`가 참일 때 `WPNJumpInPlaceFall` 슬롯을 교체합니다. 동일한 슬롯, 이동 속도 또는 애니메이션 상태를 함께 사용하는 모드와 충돌할 수 있습니다. 기본 **C** 키(Windows 가상 키 67)는 앉기 및 ZK 동작 키와 분리하세요. 전술 질주는 기본적으로 두 번 누르기 방식입니다. 선택형 전용 단축키는 기본 해제 상태이며 기존 개인 설정은 다를 수 있습니다.
* WOF는 도보 3인칭을 대상으로 합니다. 1인칭, 조준, 탑승, 특수 시점, 수중, 메뉴 전환과 복귀를 각각 확인하세요. Fusion Vehicles 연동은 버전에 따라 달라지고 WFS가 자유 카메라를 사용할 수 있습니다. 도보 구도나 FOV를 동시에 변경하는 설정은 피하세요. 시험 기준은 MWB 3인칭 질주 화각 OFF입니다. 별도 렌더러, 프레임 생성, PrismaUI, WSP, WFS, 차량 모드는 WOF 선행 조건이 아닙니다.
* 자원이 빠지면 DLL이 로드되어도 해당 동작이나 슬라이딩 기능을 사용할 수 없습니다. 최신 F4SE 로그, 표의 최종 파일 제공자, **INSTALLATION.md**의 그래프 검사 결과를 차례대로 확인하세요. 해시가 다를 때는 검사를 우회하지 말고 원본 버전을 확인하세요.

### 로컬 파일 관리

게임과 MWB, ZK 및 각 선행 모드는 해당 이용 조건에 따라 따로 확보하세요. 빌더는 로컬 원본을 읽어 행동 그래프 두 개와 WOF 규칙을 만듭니다. 게임 및 모드의 원본·생성 HKX, MWB와 ZK의 DLL, 음원, 동작 파일은 WOF 공개 압축 파일에 포함하지 않습니다. 생성 결과는 개인용으로만 관리하세요. 이 도구는 타인의 파일을 배포할 권한을 제공하지 않습니다.

### SHA-256 • Original inputs / 원본 확인

| Input | SHA-256 |
|---|---|
| MWB.dll | `0af5d001731502b2b39b7fa0cb1952143d8e96502e6b5ddb32f0bcfcaf96340a` |
| ZKFluidMovement.dll | `f5dcb21a7270f277e95d63f0a5489fe028296b10cc9d204857a0967692555e9a` |
| Slide.hkx | `2ea316b0280acbb69773f0de1607f2d6c549e7d2e45303821d5b99847fb50938` |
| MWB RaiderRootBehavior.hkx | `893d2261dae7126fbf122b529757af53256ef2e73be35029f541ade7ea130729` |
| MWB WeaponBehavior.hkx | `7e1754a723cfe48f642e491dd0f26e2c997deae2ddf55170eadb1d9e0b1ea35e` |

### SHA-256 • Private output / 개인용 생성 결과

| Output | SHA-256 |
|---|---|
| RaiderRootBehavior.hkx | `5c481ddcbca4bf3b30778df49cf11de8f0792f239905f2809168f3462a577d55` |
| WeaponBehavior.hkx | `545e4ed9cb46f7b9f52841ba9cda3e66ca119e37fff33dc73ed0c4c7e0b19383` |
| WOF5Slide.json | `c74c81f7bca153683ad9d178c4b7d3f01a645fa99245127eff56b668500e80c2` |

## Renderer and display / 렌더러와 화면

The author tested the candidate in Mod Organizer 2 at 2560×1080 with F4RHI translating D3D11 to D3D12, DLSS Performance, 2× frame generation and time scale 0.85. WOF uses engine callbacks rather than a Present hook. Generated display frames do not drive the input buffer. The DLL imports neither Direct3D nor DXGI. These observations do not certify stock DX11 in live play. 16:9, ultrawide and 30–165 Hz coverage includes synthetic tests. Third-party overlays, Pip-Boy scale overrides and individual weapon packs are outside this distribution.

제작자는 MO2, 2560×1080, F4RHI D3D12 변환, DLSS Performance, 프레임 생성 2배, 시간 배율 0.85에서 후보판을 시험했습니다. WOF의 입력과 카메라는 엔진 콜백을 사용하며 Direct3D나 DXGI에 직접 연결하지 않습니다. 기본 DX11 실플레이는 미검증입니다. 화면비 및 30~165Hz 시험에는 합성 결과가 포함됩니다. 핍보이 스케일 설정과 외부 무기팩은 배포하지 않습니다.
