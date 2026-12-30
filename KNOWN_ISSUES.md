# 알려진 한계 / Known issues · WOF 1.0

## 조준과 카메라 / ADS and camera

E7.5의 한 세션에서 머리 투영을 계산할 수 있었던 조준 진입 29건 중 3건은 첫 250ms 동안 머리 중심이 화면 수평 중앙 ±2% 안으로 들어왔다. 일부 프레임에서 어깨 이동을 요청했지만 충돌 검사 전 제안 X가 0으로 줄었다. WOF 1.0은 연속된 증거가 있을 때만 이 값을 제한적으로 보존한다. 이 수치는 투영 추정치다. WOF 1.0의 실제 머리 가림, 총기 가시성 및 조준점과 탄착은 인게임 확인이 필요하다.

In one E7.5 session, 3 of 29 ADS entries with head projections came within 2% of screen width from horizontal center during the first 250 ms. Some shoulder requests reached a zero lateral proposal before collision testing. WOF 1.0 retains a bounded offset when consecutive observations support it. These projections are estimates. WOF 1.0 still needs visual checks of head occlusion, weapon visibility, reticle and impacts.

벽과 특수 조준경에서는 엔진이나 외부 카메라가 우선한다. Roll 계산 미리보기는 화면 회전을 입증하지 않는다. 증상이 반복되면 같은 장소에서 양 어깨와 바닐라 ADS를 비교하고 사용 무기와 동작을 기록한다.

Walls and special scopes can take precedence over custom framing. A Roll preview cannot verify screen rotation. Compare both shoulders and vanilla ADS in the same location, recording weapon and action when reporting failures.

## 성능과 렌더러 / Performance and rendering

- E7.5에서 입력 처리 중 설정 구간이 77.57ms까지 지연된 사례가 있었다. WOF 1.0 설정 변경 전후의 최악 지연은 재측정해야 한다.
- One E7.5 input update spent 77.57 ms in settings processing. Remeasure WOF 1.0 tail latency across settings edits.
- 일부 렌더러 환경에서 Pip-Boy 진입 이후 장치 손실을 관측했다. 특정 플러그인이나 단일 명령을 원인으로 확정하지 못했다. 재현 시 별도 프로필에서 한 번에 한 요소만 비교하고 충돌 시각과 렌더러 기록을 함께 보존한다.
- Device loss was observed after Pip-Boy entry on some renderer configurations. A specific plugin or command has not been established as the cause. Isolate one variable per test in a separate profile and retain crash times with renderer logs.

## 호환성 / Compatibility

대상은 Steam 1.11.240.0 x64 및 F4SE 0.7.9다. 다른 런타임은 미검증이다. 설정 비교는 공유 필드만 다루며 모드 우선순위·외부 그래프·화면 출력까지 인증하지 않는다. 개인 경로와 사용자 정보는 보고 전 제거한다.

The target is Steam 1.11.240.0 x64 with F4SE 0.7.9. Other runtimes are unverified. Preset checks cover shared fields only. Verify file priority, external graphs and displayed output separately. Redact personal paths and user information before sharing reports.
