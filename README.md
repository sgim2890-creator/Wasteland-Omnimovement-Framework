# Wasteland Omnimovement Framework
[한국어 안내](README_KO.md) · [Download v1.0.0](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/tag/v1.0.0) · [Installation](INSTALL.md) · [MCM](MCM_GUIDE.md)

**WOF by rtg** brings eight-direction sprinting, sliding and a responsive shoulder camera to third-person Fallout 4. Sprint sideways or backwards while looking ahead. Enter a slide, turn your view and aim, fire or reload while momentum carries you along the original heading.

### Start playing

1. Check [the supported builds](COMPATIBILITY.md). Use Steam Fallout 4 1.11.240.0, F4SE 0.7.9, Address Library and MCM. The full setup requires Modern Weapon Behavior 3.1.0 and ZK's Fluid Movement 1.4.0 with their prerequisites.
2. Install **WOF-1.0.0-MO2.zip** in Mod Organizer 2. Follow [the local graph instructions](INSTALL.md) to build the required behavior overlay from your own installed files. Python 3.11+ is used for this step only. Never redistribute the output.
3. Open WOF in MCM. **Author's Preset** is the starting point for new installs. Save existing settings before switching. [Share a JSON preset](PRESET_GUIDE.md) or load just one of nine categories.

### What changes

* Directional speeds, acceleration, braking and reversal inertia shape movement. Sprint reentry uses a short real-time input buffer. A slide keeps its own propulsion session and yields to external movement.
* Six joints and 18 procedural rotation channels connect the pelvis, spine, neck and shoulders. Equipped weapon weight influences response. The author's setup uses 430% body motion and a 10 m slide target.
* Third-person camera framing and dynamic motion can be tuned separately. Weapon-specific visual impulses leave weapon damage and accuracy alone. The camera and body effects yield in first person. [Every menu control](MCM_REFERENCE.md) is documented.
* The author playtested the release candidate on 2560×1080 with F4RHI D3D12, DLSS, frame generation and a 0.85 time scale. These graphics settings are optional. Stock DX11 and other runtimes including OG have no live certification here. See [known issues](KNOWN_ISSUES.md) and [troubleshooting](TROUBLESHOOTING.md).

### Project

rtg designed WOF, conducted gameplay experiments, identified issues and tuned the result. AI assisted with code, analysis, tests and documentation. [Credits](CREDITS.md) · [Build](BUILD.md) · [Developer handoff](HANDOFF.md) · [API](API_REFERENCE.md)

Future research includes forward, backward, lateral and diagonal dives, airborne fire, landing into prone, 360° prone fire and further camera and animation work. No dive is included or scheduled.

**Free, source available. Redistribution requires prior written permission from rtg.** See [LICENSE](LICENSE.txt) and [third-party notices](THIRD_PARTY_NOTICES.md).
