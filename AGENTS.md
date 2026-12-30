# 기여 작업 지침 / Contributor instructions

## 작업 시작 / Before editing

- 변경된 파일과 사용자 설정을 먼저 확인한다. 지정 범위 밖의 로컬 작업, 저장 파일, 모드 우선순위를 보존한다.
- Inspect pending changes and settings. Preserve unrelated work, saves and mod priority.
- ARCHITECTURE.md와 DEVELOPER_GUIDE.md를 읽고 실제 쓰기 지점과 종료 책임을 찾는다. 다른 런타임에 주소나 가상 함수 슬롯을 그대로 적용하지 않는다.
- Trace each write and its cleanup owner using ARCHITECTURE.md and DEVELOPER_GUIDE.md. Verify addresses and virtual slots separately on each runtime.

## 변경 및 확인 / Change and verify

1. 실패 조건을 먼저 재현한다. 입력 의도, 승인, 필터 쓰기, 실제 변위와 화면 반영을 구분한다. 세션 ID나 특정 프레임에 맞춘 예외를 넣지 않는다.
2. 한 업데이트의 수평 쓰기와 AP 처리를 중복하지 않는다. 이전 세션 종료가 새 행동을 제거하지 않게 한다. 충돌, 외부 이동, 1인칭 및 조준경 보호를 유지한다.
3. 기존 CTest 대상에서 실제 런타임 판정 함수를 시험한다. 새 회귀 사례에는 정상 경로, 차단 경로와 복귀 경로를 함께 둔다. 설정 변경 시 양 언어 MCM과 공유 범위를 확인한다.
4. 게임 실행 중 설치 DLL을 교체하지 않는다. 보고서에서 빌드, 오프라인 재생, 인게임 관측을 구분한다. 배포본에 개인 경로, 로그, 촬영물이나 허가되지 않은 외부 파일을 넣지 않는다.

1. Reproduce the failure. Separate intent, approval, filter write, displacement and visible response. Avoid session or frame exceptions.
2. Keep horizontal writes and AP settlement unique. Reject stale cleanup. Retain collision, external movement, first-person and scope protections.
3. Use production decisions in the existing CTest targets. Include success, rejection and recovery. Check both MCM languages and preset scope for settings changes.
4. Leave installed DLLs untouched while the game runs. Report builds, offline replays and in-game observations separately. Exclude personal paths, logs, recordings and unauthorized third-party files from releases.
