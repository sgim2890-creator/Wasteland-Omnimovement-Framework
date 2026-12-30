# WOF 1.0.0 • Third-party notices / 외부 구성요소 고지

## Included and adapted work / 포함 및 변형 사용

Keep this notice and the complete original texts in `THIRD_PARTY_LICENSES` at the archive root or inside `Docs`. Preserve the notices embedded in the source files.

* [Motion-Matching, spring.h](https://github.com/orangeduck/Motion-Matching/blob/57b7250e0d34a4e456a34d47e24c2f05fdcc711e/spring.h) — Copyright (c) 2021 Daniel Holden. WOF adapts the residual pose convention and transition math in `src/MotionMath.h`. MIT, see `Motion-Matching-MIT.txt`. No motion database, example clips or dependencies from that project are included.
* [JSON for Modern C++ 3.12.0](https://github.com/nlohmann/json/tree/v3.12.0) — Copyright (c) 2013–2025 Niels Lohmann. WOF uses the single header for preset serialization and validation in `src/Share8.cpp`. MIT, see `json.LICENSE.MIT`. The header credits additional portions to Björn Hoehrmann (2008–2009), Florian Loitsch (2009), Evan Nemerson (2016–2021) and The Abseil Authors (2018). The pre-C++14 fallback identifies [Abseil utility code](https://github.com/abseil/abseil-cpp/blob/10cb35e459f5ecca5b2ff107635da0bfa41011b4/absl/utility/utility.h) under [Apache License 2.0](https://www.apache.org/licenses/LICENSE-2.0). WOF 1.0 builds this module in C++20 using the standard C++14 utilities. Retain the fallback attribution and Apache text with the full header in source distributions.

소스와 바이너리에 이 문서와 MIT 원문 두 개를 보존하세요. 원문은 압축 파일 루트 또는 Docs 아래의 `THIRD_PARTY_LICENSES`에 둡니다. WOF는 Daniel Holden의 자세 잔차 및 전환 계산 일부를 변형했고 JSON for Modern C++ 헤더를 프리셋 처리에 사용합니다. 헤더에는 위 기여자의 고지와 구형 C++용 Abseil 코드가 포함됩니다. WOF 1.0의 C++20 빌드는 표준 유틸리티를 사용합니다. 원본 헤더를 포함한 소스 배포 시 내부 고지와 Apache 원문도 보존하세요.

## Extender and build inputs / 스크립트 확장기 및 빌드 입력

[Fallout 4 Script Extender](https://f4se.silverlock.org/) 0.7.9 by Ian Patterson, Stephen Abel and Brendan Borthwick is installed separately. The preset bridge uses F4SE's Papyrus interface. `tools/ShareVM.cmake` compiles local SDK implementation units for Papyrus values, interfaces, game types, GameAPI and relocation, plus selected portions of PapyrusArgs and PapyrusVM. The resulting binary incorporates SDK implementation code. The SDK source tree, generated excerpts, extender DLL and loader are excluded from the archives.

Caprica compiles WOF's Papyrus scripts against locally supplied MCM declarations and Fallout 4 script flags. Obtain Mod Configuration Menu, Address Library, Modern Weapon Behavior and ZK's Fluid Movement separately. Keep the compiler, original scripts, game resources and external plugin binaries out of WOF packages. WOFGrapher is source-only. The two behavior files and the MWB rule it generates are local-use outputs. Keep recordings, extracted frames and animation assets out of public packages.

F4SE 0.7.9는 별도로 설치합니다. 프리셋 연동 DLL은 위 SDK 구현 일부를 로컬 빌드 중 컴파일해 포함합니다. SDK 소스 트리, 빌드 중 생성한 발췌 파일, 확장기 DLL과 로더는 배포본에 포함하지 않습니다. Caprica는 MCM 선언과 게임 스크립트 플래그를 참조해 WOF 스크립트를 컴파일합니다. 컴파일러, 외부 모드와 원본 스크립트는 별도로 확보합니다. WOFGrapher에는 생성 도구 소스만 포함합니다. 생성한 그래프와 규칙은 개인용입니다. 녹화 영상과 추출 프레임, 원본 및 가공 애니메이션은 배포 대상에서 제외합니다.

## Technical references / 기술 비교 자료

These revisions informed camera research. No source, DLLs or assets from these seven projects are incorporated. These are the recorded license observations at the linked revisions. 아래는 카메라 구조 비교에 사용한 당시 리비전입니다. 해당 프로젝트의 코드, DLL, 에셋을 WOF에 통합하지 않았습니다.

* [CommonLibF4, libxse](https://github.com/libxse/commonlibf4/tree/5bf0ee911e9a4218638617271940cc4103a52e97) — GPL v3 family with repository exceptions.
* [CommonLibF4, Ryan-rsm-McKenzie](https://github.com/Ryan-rsm-McKenzie/CommonLibF4/tree/67173f8d44b9a928dbab983d25e576ac5f1e83ac) — MIT.
* [Custom Camera, qudix](https://github.com/qudix/f4se-custom-camera/tree/f151eea73512457acf3becb1e78d7af5ee673791) — GPL v3.
* [FOV Slider, DCCStudios](https://github.com/DCCStudios/FOV-Slider-F4SE/tree/d648741899858278557e916beceefa5d0d5f4764) — MIT metadata in xmake.lua, no standalone license identified.
* [SmoothCam, mwilsnd](https://github.com/mwilsnd/SkyrimSE-SmoothCam/tree/e0afd09aff26e5849dac461252e5bffbd5b69d62) — no standalone project license identified.
* [FO4 TrueAim, DGerry83](https://github.com/DGerry83/FO4_TrueAim/tree/ec94d796a4b0b5944d2544dcc91c2f5bd4493584) — GPL v3.
* [True Third Person, GetRekt-OG](https://github.com/GetRekt-OG/True-Third-Person-FO4/tree/1e4e7d8030504d09bc7571b91271686cf7c39207) — MIT.

## Distribution / 배포

WOF is an independent F4SE plugin. Its build uses the SDK units listed above. The corresponding plugin source is public. Obtain the extender separately from its authors. No rights to redistribute F4SE, game content, animations or third-party mods are granted here.

WOF는 위에 명시한 SDK 구성요소를 사용한 독립 플러그인입니다. 플러그인 소스를 함께 공개합니다. F4SE는 원 제작자에게서 따로 설치하세요. 게임 에셋이나 외부 모드의 재배포 권한은 포함하지 않습니다.
