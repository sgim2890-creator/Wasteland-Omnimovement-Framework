# WOF 1.0.1 HF2 · Installation / 설치

### Install or update with MO2

1. Use **Fallout 4 Steam 1.11.240.0 x64**, **F4SE 0.7.9**, Address Library with `version-1-11-240-0.bin`, and the matching Mod Configuration Menu. Install **Modern Weapon Behavior 3.1.0** and **ZK's Fluid Movement 1.4.0** with their own requirements. Keep their original files intact.
2. Back up your profile and MCM settings. Disable older WOF, Local Graph and translation entries. Install the [English main ZIP](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/download/v1.0.1-hf2/WOF-1.0.1-HF2-EN.zip) as a separate mod and let WOF win conflicts with MWB. For Korean, install the [Korean MCM patch](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/download/v1.0.1-hf2/WOF-1.0.1-HF2-KO.zip) last.
3. Launch F4SE from MO2. HF2 generates two compatibility graphs in its own mod folder. When the Korean dialog says **WOF 그래프 생성 완료**, exit before loading a save, restart MO2, then launch F4SE again. HF2 reuses the verified files. Never redistribute the generated graphs.

### Controls and presets

In on-foot third person, move with **WASD**, hold **Shift** to sprint and tap **C** while sprinting on level ground with enough AP. Use your normal aim, fire and reload controls during the slide.

Fresh installs use rtg's **Author's Preset**. Existing settings can override it. In MCM → WOF - Omnimovement, save your settings to an empty slot on page 01 before selecting **Author's Preset**. Use **Export current settings** to share one [preset JSON](PRESET_GUIDE.md).

If the dialog repeats or sliding is unavailable, check the checks below and [file priorities](COMPATIBILITY.md) before loading a save.

---

### MO2 설치와 업데이트

1. **Steam 폴아웃 4 1.11.240.0 x64**, **F4SE 0.7.9**, `version-1-11-240-0.bin`이 포함된 Address Library와 해당 버전용 MCM을 준비하세요. **Modern Weapon Behavior 3.1.0**과 **ZK's Fluid Movement 1.4.0** 및 각 선행 모드를 원본 그대로 설치하세요.
2. 프로필과 MCM 설정을 백업하고 기존 WOF, Local Graph, 번역 모드를 끄세요. [영문 본체](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/download/v1.0.1-hf2/WOF-1.0.1-HF2-EN.zip)를 독립 모드로 설치해 MWB와의 충돌에서 WOF가 우선하도록 하고 [한국어 MCM 패치](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/download/v1.0.1-hf2/WOF-1.0.1-HF2-KO.zip)를 마지막에 적용하세요.
3. MO2에서 F4SE를 실행하세요. **WOF 그래프 생성 완료** 안내가 뜨면 세이브를 열기 전에 게임을 종료하고 MO2를 재시작한 뒤 F4SE를 다시 실행하세요. 이후에는 검증된 파일을 재사용합니다. 생성한 그래프는 재배포하지 마세요.

### 조작과 설정

3인칭에서 **WASD**로 이동하고 **Shift**를 누른 채 질주하세요. AP가 충분할 때 평지에서 질주 중 **C**를 누르면 슬라이딩합니다. 활주 중에도 평소 조준·사격·재장전 키를 사용하세요.

신규 설치 기본값은 rtg의 **제작자 설정**입니다. 기존 설정이 우선할 수 있으니 MCM → WOF - Omnimovement → 01에서 빈 슬롯에 저장한 뒤 **제작자 설정**을 적용하세요. 현재 설정을 내보내고 [프리셋 JSON](PRESET_GUIDE.md)만 공유하세요.

안내가 반복되거나 슬라이딩이 작동하지 않으면 세이브를 열기 전에 아래 설치 확인 항목와 [파일 우선순위](COMPATIBILITY.md)를 확인하세요.

### Check the installation / 설치 확인

- MO2 Data → `Meshes/Actors/Character/Behaviors/` → `RaiderRootBehavior.hkx` and `WeaponBehavior.hkx`. After restart, both must come from HF2. Keep MWB and WOF in separate folders. HF2 reads MWB originals without modifying them. WOF supplies MWB_Custom.ini with third-person sprint FOV disabled.
- 재실행 후 위 파일 두 개의 제공자가 HF2인지 확인하세요. MWB와 WOF는 별도 폴더에 설치하세요. MWB 원본은 변경하지 않습니다. WOF의 MWB_Custom.ini는 3인칭 질주 FOV를 끕니다.
- If generation fails, check the exact dependency builds, write access and the stock skeleton. Disable conflicting overrides. Reinstall only HF2 into a clean folder if its files are damaged. To roll back, disable HF2 and its translation and restore your previous profile including its matching graph.
- 생성 실패 시 선행 모드 버전, 쓰기 권한과 원본 스켈레톤을 확인하세요. 파일 충돌을 해소하고 손상이 있으면 HF2만 새 폴더에 재설치하세요. 복구 시 HF2와 번역을 끄고 해당 버전의 그래프가 포함된 이전 프로필로 돌아가세요.
- [Troubleshooting / 문제 해결](TROUBLESHOOTING.md)

### Share / 공유

Under `Documents/My Games/Fallout4/F4SE/WOF/Presets/`, share the selected `Export/SlotN.json` only. Put received JSON files in `Community/`, refresh the community list on page 01, preview and apply. Exporting again to the same slot replaces the previous export.

위 경로에서 선택한 슬롯의 JSON만 전달하세요. 받은 파일은 Community 폴더에 넣고 01에서 커뮤니티 목록을 새로고침한 뒤 변경점을 확인하고 적용하세요. 같은 번호로 다시 내보내면 이전 파일을 덮어씁니다.
