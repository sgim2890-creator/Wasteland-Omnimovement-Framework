# Wasteland Omnimovement Framework
[English](README.md) · [설치](INSTALL.md) · [MCM 설정 사전](MCM_REFERENCE_KO.md)

**rtg의 WOF**는 폴아웃 4의 3인칭 이동과 전투를 연결합니다. 전방을 바라본 채 측면이나 후방으로 질주하고, 원하는 방향으로 슬라이딩하면서 시선을 돌려 조준·사격·재장전할 수 있습니다.

### MO2 설치와 업데이트

1. **Steam 폴아웃 4 1.11.240.0 x64**, **F4SE 0.7.9**, `version-1-11-240-0.bin`이 포함된 Address Library와 해당 버전용 MCM을 준비하세요. **Modern Weapon Behavior 3.1.0**과 **ZK's Fluid Movement 1.4.0** 및 각 선행 모드를 원본 그대로 설치하세요.
2. 프로필과 MCM 설정을 백업하고 기존 WOF, Local Graph, 번역 모드를 끄세요. [영문 본체](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/download/v1.0.1-hf2/WOF-1.0.1-HF2-EN.zip)를 독립 모드로 설치해 MWB와의 충돌에서 WOF가 우선하도록 하고 [한국어 MCM 패치](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/download/v1.0.1-hf2/WOF-1.0.1-HF2-KO.zip)를 마지막에 적용하세요.
3. MO2에서 F4SE를 실행하세요. **WOF 그래프 생성 완료** 안내가 뜨면 세이브를 열기 전에 게임을 종료하고 MO2를 재시작한 뒤 F4SE를 다시 실행하세요. 이후에는 검증된 파일을 재사용합니다. 생성한 그래프는 재배포하지 마세요.

### 조작과 설정

3인칭에서 **WASD**로 이동하고 **Shift**를 누른 채 질주하세요. AP가 충분할 때 평지에서 질주 중 **C**를 누르면 슬라이딩합니다. 활주 중에도 평소 조준·사격·재장전 키를 사용하세요.

신규 설치 기본값은 rtg의 **제작자 설정**입니다. 기존 설정이 우선할 수 있으니 MCM → WOF - Omnimovement → 01에서 빈 슬롯에 저장한 뒤 **제작자 설정**을 적용하세요. 현재 설정을 내보내고 [프리셋 JSON](PRESET_GUIDE.md)만 공유하세요.

안내가 반복되거나 슬라이딩이 작동하지 않으면 세이브를 열기 전에 [설치 안내](INSTALL.md)와 [파일 우선순위](COMPATIBILITY.md)를 확인하세요.

### 주요 기능

- 8방향 질주, 방향별 속도, 가속·감속과 급반전 관성, 연속 질주 입력 보존 및 독립적인 슬라이딩 추진을 제공합니다.
- 골반부터 양쪽 쇄골까지 6관절 18채널로 자세를 보정합니다. 장착 무기의 무게를 반영하며 제작자 설정은 신체 관성 430%, 슬라이딩 목표 거리 10m입니다.
- 어깨 구도와 동적 카메라 움직임을 따로 조절합니다. 사격 피드백은 시각 효과이며 명중률과 피해량을 바꾸지 않습니다. 1인칭에서 신체·카메라 연출은 양보합니다.

제작자는 2560×1080, F4RHI D3D12, DLSS, 프레임 생성, 시간 배율 0.85에서 출시 후보판을 시험했습니다. 이 그래픽 환경은 선택 사항입니다. 기본 DX11과 OG 등 다른 런타임의 실플레이는 미검증입니다. [알려진 문제](KNOWN_ISSUES.md)와 [문제 해결](TROUBLESHOOTING.md)을 확인하세요.

rtg가 기획, 실험, 실플레이, 문제 발견과 튜닝을 직접 담당하고 AI가 코드 작성, 분석, 테스트와 문서화를 도왔습니다. [개발 인수인계](HANDOFF.md) · [외부 소스 고지](THIRD_PARTY_NOTICES.md)

향후 연구 후보는 전후·측면·대각선 다이빙, 공중 사격, 착지와 엎드리기 연계, 360도 엎드려 사격 및 카메라와 절차적 움직임 개선입니다. 이번 버전에 다이빙은 없으며 일정은 미정입니다.

**무료 사용 및 소스 열람을 허용합니다. 원본과 수정본의 재배포는 rtg의 사전 서면 허가가 필요합니다.** [라이선스](LICENSE.txt)
