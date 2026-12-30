# 개발자 안내 / Developer guide

## 선택적 연동 / Optional integration

Steam Fallout 4 1.11.240.0 x64 · F4SE 0.7.9 · WOF 1.0.0

이미 로드된 WastelandOmnimovement.dll에서 필요한 심볼만 조회한다. 버전·크기·자료 유효성 검사에 실패하면 해당 업데이트의 연동을 건너뛴다. 아래는 플러그인 초기화 이후 DLL이 로드된 동안의 조회 예시다.

Resolve only the symbols you use from the loaded DLL. Skip integration on a missing module, version mismatch or unavailable sample. This example runs after plugin initialization while the module remains loaded.

```cpp
#include <windows.h>
#include "WOF_RC1.h"

bool ReadCurrentWof(WOF_StateV1& value) {
    value = {};
    const auto mod = GetModuleHandleW(L"WastelandOmnimovement.dll");
    if (!mod) return false;
    const auto version = reinterpret_cast<decltype(&WOF_GetAPIVersion)>(
        GetProcAddress(mod, "WOF_GetAPIVersion"));
    const auto read = reinterpret_cast<decltype(&WOF_ReadState)>(
        GetProcAddress(mod, "WOF_ReadState"));
    return version && version() == 1 && read &&
           read(&value, sizeof value) && value.version == 1 &&
           value.size == sizeof value && value.active != 0;
}
```

- V1은 80바이트다. frame으로 중복 처리하지 않도록 하고 velocityValid를 확인한 뒤 월드 XY 속도를 사용한다. slideReserved는 예약, slideWrite는 쓰기 관측이다. slideProgress는 0~1이다.
- V1 is 80 bytes. Deduplicate by frame and check velocityValid before reading world XY velocity. slideReserved indicates reservation. slideWrite records a write. Progress is normalized to 0–1.
- 기존 IsVirtualSprinting()은 Hybrid 경로로 한정된다. V1의 virtualSprint에는 UnifiedGraph 쓰기도 포함될 수 있다.
- Legacy IsVirtualSprinting() covers Hybrid. The V1 virtualSprint flag may also include UnifiedGraph writes.

## 카메라 양보 / Camera yield

| 호출 / Call | 계약 | Contract |
|---|---|---|
| WOF_RequestCameraYield(ms) | 1~5000ms 실시간. 현재 소유 중이고 유효한 요청만 토큰을 받는다. 0이면 중단한다. | Accepts 1–5000 wall-clock ms. A valid request while WOF owns the camera can receive a token. Stop on zero. |
| WOF_CameraYielded(token) | 다음 업데이트에서 확인한다. 대기 루프를 돌리지 않는다. 만료·불일치·미확인 시 쓰지 않는다. | Check on subsequent updates without spinning. No writes on expiry, mismatch or missing confirmation. |
| WOF_ReturnCamera(token) | 외부 쓰기를 먼저 중지하고 같은 토큰으로 반환한다. 지연된 반환 실패 시 새 토큰에 적용하지 않는다. | Stop external writes first. Return the same token. Never apply a failed late return to a new token. |

확인은 WOF의 양보에만 해당한다. 외부 모드나 엔진의 시점을 배타적으로 소유한다는 뜻은 아니다. 로드 경계에서 저장한 프레임과 토큰을 폐기한다.

Confirmation covers WOF alone. Other camera providers and the engine retain their own authority. Discard cached frames and tokens across loads.

## 설정 확장 / Extending settings

새 항목은 설정 구조체, INI, 검증 범위, MCM 양 언어, 실제 소비 코드 순으로 추적한다. 공유할 값에 한해 기존 키·그룹·자료형과 충돌하지 않게 ShareFields.inc, config/share8.json, config/Author.json을 대조한다. 저장 후 재조회와 취소·부분 적용·복원을 검사한다.

Trace a new option across the settings structure, INI, validation bounds, both MCM languages and its runtime consumer. For portable fields check key, group and type consistency across ShareFields.inc, config/share8.json and config/Author.json. Test readback, cancellation, partial application and restore.
