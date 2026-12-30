# 변경 이력 / Changelog

## 1.0.1 HF2

- Generate two local graphs after plugin loading. Restart MO2 once. HF2 uses the standard MO2 file priority.
- 플러그인 로드 후 호환 그래프 두 개를 자동 생성합니다. MO2 재시작 후 검증된 파일을 재사용합니다. 게임플레이 설정은 유지합니다.




## 1.0.0 · E8

| 영역 / Area | 한국어 | English |
|---|---|---|
| Presets | 제작자 설정과 사용자 슬롯을 구분하고 미리보기, 그룹 선택 적용, 적용 전 값 복원을 제공한다. 공유 설정은 키와 범위를 검증한다. | Separates author settings from user slots. Adds preview, category selection, restore and shared field validation. |
| Camera | 구도와 동역학을 독립 선택할 수 있다. 같은 어깨의 조준 전환에서 직전 전달 증거를 조건부로 활용하며 엔진의 충돌 판정을 유지한다. | Allows independent framing and dynamics. Same-shoulder ADS transitions conditionally reuse prior placement evidence while preserving native collision resolution. |
| API | V1 상태 조회와 확인·만료·반환 절차가 있는 카메라 양보 요청을 제공한다. 기존 조회 함수도 유지한다. | Adds a V1 state snapshot and camera yield with confirmation, timeout and return. Retains legacy queries. |
| Diagnostics | 조준 시 요청과 엔진 전달 간 차이를 비교할 E8Shoulder 계측을 추가했다. | Adds E8Shoulder diagnostics for comparing ADS proposals and engine placement. |

## 실험 버전의 주요 변화 / Experimental milestones

- **E7.5** · 사격 충격 및 복귀, 이동 복구와 구간별 성능 계측. Firing impulse and recovery, movement recovery and segmented timing.
- **E7.3–7.4** · 화면 구도와 운동 강도를 분리하고 MWII·BO6 계열, 미세 움직임, 관절·무기 반응을 추가했다. Separated framing from motion gain and introduced MWII and BO6 profiles, micro motion, joint and weapon response.
- **E7.0–7.2** · 3인칭 카메라 제안과 후속 관측, 정지 검증과 동적 카메라 설정을 구축했다. Introduced third-person camera placement, follow-up observation, stationary proof and dynamic controls.
- **E6 계열 / E6 series** · 6관절 신체 관성, 이동 제어권, 질주 재입력 버퍼와 슬라이딩 복구를 개발했다. Added six-joint inertia, movement ownership, sprint reentry buffering and slide recovery.

이 목록은 구현 이력이다. WOF 1.0의 플레이 검증 한계는 KNOWN_ISSUES.md에서 확인한다.

This is an implementation history. See KNOWN_ISSUES.md for WOF 1.0 gameplay verification limits.
