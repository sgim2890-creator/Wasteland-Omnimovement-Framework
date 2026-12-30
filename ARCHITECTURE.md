# WOF 1.0.0 · 구조 / Architecture

## 실행 경로 / Runtime

| 소스 / Source | 한국어 | English |
|---|---|---|
| src/Main.cpp, Runtime.cpp, Bridge.cpp | 플러그인 초기화와 콜백을 연결한다. 입력 시점에 읽은 상태와 실제 이동 필터가 쓴 결과는 서로 다른 시점의 증거다. | The plugin connects runtime callbacks. An input sample and the resulting movement filter write are distinct observations. |
| src/Ownership/InputBuffer.h, SprintReentry.h | 입력 의도를 실제 시간으로 제한한다. 일시적인 종료 대기는 재검사하고 해제·만료된 요청은 폐기한다. | Bounded real-time intents allow cleanup retries. Release and expiry discard pending requests. |
| src/Ownership/MovementDriver.h, MovementOwnership.h, MovementSpeed.h | 상태와 세대를 검증한 후 현재 업데이트의 수평 쓰기를 승인한다. 수영 복귀 중 일반 이동 재검증과 다음 슬라이딩 자격을 분리한다. | Environment and generation checks gate horizontal writes for the current update. Returning from water requires separate evidence for locomotion and sliding. |
| src/SlideController.h, SlideWitness.h, ActionPoints.h, StopWatchdog.h | 진입 방향과 추진 세션을 유지하며 무기 동작, 비용 정산, 자세 종료를 별도로 추적한다. | A slide retains its entry heading. Weapon activity, cost settlement and pose cleanup have separate lifetimes. |
| src/ProceduralMotion.h, MultiBone.inl, WeaponDynamics.inl | 장착 무기 및 실제 이동 정보를 사용한다. Stage E의 6관절 18채널 명령과 최종 뼈 자세를 분리해 검증한다. | Motion uses equipped weapon and movement observations. Verify six-joint, 18-channel commands separately from final bone transforms. |
| src/Recorder.cpp, CameraTrace71.h | 프레임과 세션으로 계측을 결합한다. 기록 누락은 미확인으로 남긴다. | Join observations by frame and session. Preserve missing data as unknown. |

## 카메라 / Camera

CameraRuntime.h → CameraStudio72.h → CameraComposition73.h 및 CameraDynamics74.h → CameraOutput.cpp → CameraProbe71.h

기본·조준 구도를 동적 배율과 분리한다. Gunplay75.h에서 사격 반응을 계산한다. 어깨 보존은 연속된 이전 카메라 증거와 동일 무기를 요구하며 엔진 충돌 검사 전 제안만 제한한다. 실제 눈 위치, 머리 투영, HUD 조준점과 탄착은 별도 검증 대상이다. 카메라 양보는 이동 임대를 해제하지 않는다.

Composition and ADS framing are independent of motion strength. Gunplay75.h computes firing feedback. Shoulder continuity requires linked camera evidence and matching weapon identity. It bounds the proposal before native collision resolution. Verify eye position, projected head, HUD reticle and impacts separately. Camera yield leaves movement leases intact.

## 설정과 외부 경계 / Settings and public boundary

SettingsManager.h는 [WOF] 기본값과 MCM 덮어쓰기를 검증한다. Share8.cpp의 슬롯과 공유 설정은 ShareFields.inc의 허용 목록을 따르며 ShareVM.cpp가 Papyrus에 연결한다. 적용 중간값을 실시간 제어 입력으로 사용하지 않는다. 외부에는 include/WOF_RC1.h의 값 복사본과 기한이 있는 카메라 양보 요청만 제공한다. 기존 조회 함수는 include/WOF_API.h에 있다.

SettingsManager.h validates [WOF] defaults and MCM overrides. Share8.cpp handles slots and shared profiles through the ShareFields.inc allowlist. ShareVM.cpp bridges Papyrus. Avoid consuming partial profile changes. The WOF 1.0 interface exposes copied state and time-limited camera yield. Legacy queries live in include/WOF_API.h.
