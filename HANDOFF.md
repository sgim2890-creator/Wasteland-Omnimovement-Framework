# WOF 1.0 → E9 인계 / Handoff

## 먼저 확인할 사항 / First checks

- WOF 1.0의 카메라·이동·설정 공유 변경을 독립적으로 검증한다. 기존 프로필과 새 프로필에서 슬롯 저장, 선택 적용, 직전 설정 복원, 재로드를 비교한다.
- Validate camera, movement and shared presets independently. Compare existing and clean profiles through save, partial apply, undo and reload.
- 조준 진입 전후 0.5초를 기록한다. 정지, 급반전, 재조준, 슬라이딩·기립, 어깨 변경과 벽 밀착을 좌우로 반복한다. E8Shoulder 기록, 실제 시점, 머리 투영, 조준점과 탄착을 나란히 검토한다.
- Record half a second on each side of ADS transitions. Repeat stationary, reversal, re-aim, slide, rise, shoulder swap and wall tests on both sides. Compare E8Shoulder, camera position, projected head, reticle and impacts.
- 장시간 설정 처리와 카메라 호출 시간을 분리해 추적한다. 프레임 생성 화면 수를 게임 업데이트 횟수로 사용하지 않는다.
- Time settings processing separately from camera callbacks. Count game updates independently of generated display frames.

## 다음 이동 행동 / Future movement actions

E9 다이빙은 제안 단계다. 기존 슬라이딩을 변경하기 전에 별도 합성 행동으로 다음 순서를 시험한다.

Diving is proposed for E9. Exercise the following sequence with a synthetic action before changing the slide path.

| 단계 / Stage | 설계 조건 | Design condition |
|---|---|---|
| Intent | InputBuffer에 독립된 수명·우선순위·해제 규칙을 지정한다. | Give InputBuffer a distinct expiry, priority and release policy. |
| Transfer | 필수 자원을 한 번에 인계한다. 실패하면 현재 행동과 엔진 상태를 재검증한다. | Transfer all mandatory resources together. Revalidate current action and engine state on failure. |
| Air | 수직 물리와 충돌은 엔진에 남긴다. 상체 전투와 하체 자세를 분리한다. | Delegate vertical physics and collision to the engine. Separate upper-body combat from lower-body pose. |
| Land | 실제 접지와 세대를 확인한 뒤 기립 또는 외부 행동으로 인계한다. | Verify contact and generation before transferring to recovery or an external action. |
| Cleanup | 만료된 속도, AP, 마스크, 지연 이벤트와 카메라 복귀를 각각 시험한다. | Test expired commands, AP, masks, delayed events and camera recovery independently. |

공개 V1 구조체는 고정한다. 신규 관측값이 필요하면 버전을 분리한다. 외부 포복 모드의 지원 여부는 아직 확인되지 않았다.

Keep the public V1 layout fixed. Version additional observations separately. External prone integrations remain unverified.

## Reproduction / 재현
[Architecture](ARCHITECTURE.md) · [Build](BUILD.md) · [Developer guide](DEVELOPER_GUIDE.md) · [API](API_REFERENCE.md)

Run python diagnostics/ads8.py SESSION.log --out results on a complete local session with diagnostics enabled. Use --replay build/Release/WofCamera74.exe for conditional reconstruction. Compare E71Probe and E8Shoulder by frame and update sequence. Run python diagnostics/analyze.py LOG_FOLDER --json for CSV summaries. Keep crash reports and captures private. Synthetic playback cannot verify rendered output.

진단을 켜고 수집한 단일 세션에서 위 명령을 사용합니다. 프레임과 업데이트 번호로 어깨 명령과 다음 관측을 대조합니다. 합성 시험과 화면 확인을 구분하고 개인 로그나 영상을 배포하지 마세요.
