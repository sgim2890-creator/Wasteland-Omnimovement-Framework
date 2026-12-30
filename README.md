# Wasteland Omnimovement Framework
[한국어 안내](README_KO.md) · [Installation](INSTALL.md) · [MCM](MCM_GUIDE.md)

**WOF by rtg** brings eight-direction sprinting, sliding and a responsive shoulder camera to third-person Fallout 4. Sprint sideways or backwards while looking ahead. Enter a slide, turn your view and aim, fire or reload while momentum carries you along the original heading.

### Install or update with MO2

1. Use **Fallout 4 Steam 1.11.240.0 x64**, **F4SE 0.7.9**, Address Library with `version-1-11-240-0.bin`, and the matching Mod Configuration Menu. Install **Modern Weapon Behavior 3.1.0** and **ZK's Fluid Movement 1.4.0** with their own requirements. Keep their original files intact.
2. Back up your profile and MCM settings. Disable older WOF, Local Graph and translation entries. Install the [English main ZIP](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/download/v1.0.1-hf2/WOF-1.0.1-HF2-EN.zip) as a separate mod and let WOF win conflicts with MWB. For Korean, install the [Korean MCM patch](https://github.com/sgim2890-creator/Wasteland-Omnimovement-Framework/releases/download/v1.0.1-hf2/WOF-1.0.1-HF2-KO.zip) last.
3. Launch F4SE from MO2. HF2 generates two compatibility graphs in its own mod folder. When the Korean dialog says **WOF 그래프 생성 완료**, exit before loading a save, restart MO2, then launch F4SE again. HF2 reuses the verified files. Never redistribute the generated graphs.

### Controls and presets

In on-foot third person, move with **WASD**, hold **Shift** to sprint and tap **C** while sprinting on level ground with enough AP. Use your normal aim, fire and reload controls during the slide.

Fresh installs use rtg's **Author's Preset**. Existing settings can override it. In MCM → WOF - Omnimovement, save your settings to an empty slot on page 01 before selecting **Author's Preset**. Use **Export current settings** to share one [preset JSON](PRESET_GUIDE.md).

If the dialog repeats or sliding is unavailable, check the [installation guide](INSTALL.md) and [file priorities](COMPATIBILITY.md) before loading a save.

### What changes

* Directional speeds, acceleration, braking and reversal inertia shape movement. Sprint reentry uses a short real-time input buffer. A slide keeps its own propulsion session and yields to external movement.
* Six joints and 18 procedural rotation channels connect the pelvis, spine, neck and shoulders. Equipped weapon weight influences response. The author's setup uses 430% body motion and a 10 m slide target.
* Third-person camera framing and dynamic motion can be tuned separately. Weapon-specific visual impulses leave weapon damage and accuracy alone. The camera and body effects yield in first person. [Every menu control](MCM_REFERENCE.md) is documented.
* The author playtested the release candidate on 2560×1080 with F4RHI D3D12, DLSS, frame generation and a 0.85 time scale. These graphics settings are optional. Stock DX11 and other runtimes including OG have no live certification here. See [known issues](KNOWN_ISSUES.md) and [troubleshooting](TROUBLESHOOTING.md).

### Project

rtg designed WOF, conducted gameplay experiments, identified issues and tuned the result. AI assisted with code, analysis, tests and documentation. [Credits](CREDITS.md) · [Build](BUILD.md) · [Developer handoff](HANDOFF.md) · [API](API_REFERENCE.md)

Future research includes forward, backward, lateral and diagonal dives, airborne fire, landing into prone, 360° prone fire and further camera and animation work. No dive is included or scheduled.

**Free, source available. Redistribution requires prior written permission from rtg.** See [LICENSE](LICENSE.txt) and [third-party notices](THIRD_PARTY_NOTICES.md).
