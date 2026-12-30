# Build / 빌드

Use Windows x64, Visual Studio 2022 with Desktop C++, MASM and the Windows SDK, CMake 3.24+, and Python 3.11+. Extract the exact [F4SE 0.7.9 SDK](https://f4se.silverlock.org/) separately. Select the folder containing `f4se/PapyrusVM.h` and `f4se_common`. Run in the extracted Source root. Avoid paths containing non-ASCII characters in third-party build tools.

Windows x64, Visual Studio 2022 데스크톱 C++, MASM, Windows SDK, CMake 3.24 이상 및 Python 3.11 이상이 필요합니다. F4SE 0.7.9 소스를 별도로 준비해 `f4se/PapyrusVM.h`와 `f4se_common`이 있는 디렉터리를 지정합니다. Source 압축을 푼 루트에서 실행합니다.

```powershell
$env:WOF_F4SE_SDK = (Resolve-Path ..\f4se-0.7.9).Path
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
python -B -X utf8 tools/share8.py --check
python -B -X utf8 tools/generate_mcm.py --check
```

Use `build/Release/WastelandOmnimovement.dll` with `distribution/WastelandOmnimovement.ini`. The config template is a development fixture. Use both compiled scripts from `mcm/Scripts` and the locale config plus common `settings.ini`. See MCM_GUIDE for regenerating PEX with Caprica, MCM script sources and flags. Official values come from `config/share8.json`. Regenerate the table and JSON with `python tools/share8.py` only after reviewing the field list. Do not distribute personal files. Graph101.cpp runs once at PostPostLoad. Ship distribution/WOF-HF2.txt unchanged next to the DLL and config/WOF5Slide.json under F4SE/Plugins/MWB. Only the standalone C++ suite and public generators are intended for this archive.

배포용 INI는 `distribution`에 있습니다. `config` 템플릿은 개발용입니다. 빌드된 DLL에 두 PEX와 해당 언어의 config.json 및 공통 settings.ini를 조합합니다. 스크립트 재컴파일은 MCM_GUIDE를 참조하세요. 공식 필드 검토 후 `python tools/share8.py`로 내장 표와 JSON을 함께 생성합니다. DLL 옆에 distribution/WOF-HF2.txt를 원본 그대로 두고 F4SE/Plugins/MWB에 config/WOF5Slide.json을 설치합니다. 비공개 세션 자료와 개발자용 자동 설치 도구는 제공하지 않습니다.
