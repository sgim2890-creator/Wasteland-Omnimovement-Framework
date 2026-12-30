# WOF 1.0 · Native API v1

## English

Use Windows x64 C linkage and default packing. Resolve the exact names in `include/WOF_RC1.h` from the already loaded DLL, as in `examples/ReadWOF.cpp`. No import library is needed. Call after startup outside hooks, loader lock and shutdown. Skip the integration if an export is absent.

* `WOF_GetAPIVersion()` returns 1. Pass a writable 80-byte `WOF_StateV1` and its byte size to `WOF_ReadState`. False means unavailable, including stale input or lifecycle changes. Discard that sample.
* `frame` identifies the published game update. A repeated frame can gain a movement-filter result. `active` is the master gate. `sprint` is effective sprint and `virtualSprint` flags virtual or unified non-vanilla sprint. World XY direction is useful during sprint. Check `velocityValid` before using XY displacement per real second. There is no engine pointer.
* `slideSession`, `slideReserved`, `slideWrite` and normalized `slideProgress` describe the slide proposal. A write flag cannot prove displacement. `bodyEnabled` is configuration, `cameraOwned` is WOF ownership. Neither proves a render.
* `WOF_RequestCameraYield(ms)` accepts 1–5000 wall milliseconds while WOF owns the camera. Zero denies a request. A token only reserves a request. Poll `WOF_CameraYielded(token)` on later updates. Start only after true, check every update, stop before expiry or immediately on false, and call `WOF_ReturnCamera(token)` once after stopping. Never spin. Timeout runs from the request. Check other camera owners independently. WOF guarantees no rights over them.
* Lifecycle changes invalidate tokens. This API does not grant movement, AP, graph, input or skeleton write access. Legacy exports keep their original semantics. Binary linkage is tested offline. Live cross-plugin arbitration still needs a game test.

## 한국어

`include/WOF_RC1.h`의 Windows x64 기본 정렬과 C 호출 규약을 사용합니다. 초기화 후 이미 로드된 DLL에서 `examples/ReadWOF.cpp`처럼 함수 주소를 찾습니다. 훅 내부나 로더 잠금 중, 종료 중에는 호출하지 마세요. 함수가 없으면 연동을 건너뜁니다.

* `WOF_GetAPIVersion()`이 1인지 확인합니다. `WOF_ReadState`에 쓰기 가능한 80바이트 구조체와 크기를 넘깁니다. 값이 오래됐거나 세션이 바뀌어 false가 반환되면 표본을 버립니다.
* `frame`은 게임 업데이트 번호입니다. 같은 번호에도 필터 결과가 추가될 수 있습니다. `active`는 활성 설정, `sprint`는 유효 질주, `virtualSprint`는 가상 또는 비바닐라 통합 질주입니다. 질주 방향은 월드 XY이며 `velocityValid`가 참일 때 속도는 실시간 초당 월드 좌표 변화입니다.
* `slideSession`은 세션 번호, `slideReserved`는 예약, `slideWrite`는 쓰기 의도, `slideProgress`는 0~1 진행률입니다. 실제 이동 결과는 별도 확인합니다. `bodyEnabled`는 신체 기능 설정, `cameraOwned`는 카메라 소유 상태입니다.
* `WOF_RequestCameraYield(ms)`는 WOF가 제어할 때 실시간 1~5000ms 동안 양보를 요청합니다. 0은 거절입니다. 토큰이 있어도 다음 업데이트에서 `WOF_CameraYielded(token)`이 참이 될 때까지 기다립니다. 매번 재확인하고 거짓이 되거나 요청 시점 기준 기한이 다가오면 쓰기를 멈춘 후 `WOF_ReturnCamera(token)`으로 한 번 반환합니다. 대기 루프를 돌리지 마세요. 다른 모드와의 협의는 별도입니다.
* 로드 등으로 토큰이 무효화됩니다. 이동, AP, 그래프, 입력 및 관절 강제 쓰기는 제공하지 않습니다. 기존 API의 의미는 유지됩니다. 실제 다른 플러그인과의 양보 시험은 남아 있습니다.
