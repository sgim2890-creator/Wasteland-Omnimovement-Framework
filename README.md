> Distribution is temporarily suspended pending permission clarification with the MWB author. Source code remains publicly available for transparency and technical review.
>
> MWB 제작자와의 허가 조건 확인을 위해 배포를 일시 중단했습니다. 투명성과 기술적 검토를 위해 소스코드는 공개 상태로 유지합니다.

# Wasteland Omnimovement Framework
[한국어 안내](README_KO.md) · [MCM](MCM_GUIDE.md)

**WOF by rtg** brings eight-direction sprinting, sliding and a responsive shoulder camera to third-person Fallout 4. Sprint sideways or backwards while looking ahead. Enter a slide, turn your view and aim, fire or reload while momentum carries you along the original heading.

### Existing installations

Installer downloads are temporarily unavailable. The following guidance is for existing installations.

Open WOF in MCM. **Author's Preset** is the starting point for new installs. Save existing settings before switching. [Share a JSON preset](PRESET_GUIDE.md) or load just one of nine categories.

### What changes

* Directional speeds, acceleration, braking and reversal inertia shape movement. Sprint reentry uses a short real-time input buffer. A slide keeps its own propulsion session and yields to external movement.
* Six joints and 18 procedural rotation channels connect the pelvis, spine, neck and shoulders. Equipped weapon weight influences response. The author's setup uses 430% body motion and a 10 m slide target.
* Third-person camera framing and dynamic motion can be tuned separately. Weapon-specific visual impulses leave weapon damage and accuracy alone. The camera and body effects yield in first person. [Every menu control](MCM_REFERENCE.md) is documented.
* The author playtested the release candidate on 2560×1080 with F4RHI D3D12, DLSS, frame generation and a 0.85 time scale. These graphics settings are optional. Stock DX11 and other runtimes including OG have no live certification here. See [known issues](KNOWN_ISSUES.md) and [troubleshooting](TROUBLESHOOTING.md).

### Project

rtg designed WOF, conducted gameplay experiments, identified issues and tuned the result. AI assisted with code, analysis, tests and documentation. [Credits](CREDITS.md) · [Build](BUILD.md) · [Developer handoff](HANDOFF.md) · [API](API_REFERENCE.md)

Future research includes forward, backward, lateral and diagonal dives, airborne fire, landing into prone, 360° prone fire and further camera and animation work. No dive is included or scheduled.

**Free, source available. Redistribution requires prior written permission from rtg.** See [LICENSE](LICENSE.txt) and [third-party notices](THIRD_PARTY_NOTICES.md).
