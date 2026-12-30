# WOF 1.0.0 · Control reference

[MCM](MCM_GUIDE.md) · [JSON](PRESET_GUIDE.md)

Use the defaults as the recommended starting point. Select Custom for direct adjustments. Higher ms means longer timing. Higher multipliers strengthen the effect within safety limits. Toggle 1 is on. Save a slot before editing. Undo restores the snapshot before the last preset application.

## WOF

### WOF   1.0.0 E8.0   ·   rtg

**Author's Preset**
A complete gameplay preset personally tuned by rtg, the creator of WOF, through extensive in-game testing.

Includes movement, procedural body motion, sliding, camera composition and gunplay feedback.

Recommended if you are unsure which settings to use.

**Current preset status**
Check whether the current menu values match the author's preset.

**Restore previous settings**
Restore your gameplay settings from just before the last preset change.

Choose a slot and load scope on page 01 before saving or loading.

**Refresh user list**
Show saved names and available slots.

**Save current settings**
Replace the selected slot with current settings. Optional name fields are below.

**Load user preset**
Load the chosen scope from this slot. Keep hotkeys and diagnostics.

### Choose a page on the left

01 Manage and share · 02–08 Movement · 10 Sliding · 11–13 Body motion

15–25 Camera · 26–27 Gunplay · Diagnostics on 09, 14, 16 and 21

Close the menu to apply changes. No game restart is required.

## 01. Presets and general

### WOF 1.0.0 E8.0 · rtg

**Author's Preset**
A complete gameplay preset personally tuned by rtg, the creator of WOF, through extensive in-game testing.

Includes movement, procedural body motion, sliding, camera composition and gunplay feedback.

Recommended if you are unsure which settings to use.

**Current preset status**
Check whether the current menu values match the author's preset.

**Restore previous settings**
Restore your gameplay settings from just before the last preset change.

Close the menu to apply settings. No game restart is required.

### Manage presets

**User slot**  Default 1 · iShareSlot8 · 1 – 10
Select a save or load slot. Choosing a number alone keeps your current settings. Default 1. [1-10]

**Refresh user list**
Show saved names and available slots.

**Save current settings**
Replace the selected slot with current settings. Optional name fields are below.

**Apply scope**  Default 0 · All · iShareCategory8
Limit previews and loads below. The top Author's Preset button always applies all. Default All.

**Preview user preset**
Compare the selected slot with current settings without applying changes.

**Load user preset**
Load the chosen scope from this slot. Keep hotkeys and diagnostics.

**Preview author's preset**
Check which settings the author's preset would change for this scope.

**Load author's preset by scope**
Apply the author's settings to the chosen scope only.

### Share presets

All three fields are optional. Exported presets include this information.

Use one line without /, \, :, < or >.

**Preset name**  Default — · sShareTitle8
Name for saving or exporting. Limit 96 UTF-8 bytes. Default empty.

**Description**  Default — · sShareDescription8
Describe the play style. Limit 320 UTF-8 bytes. Default empty.

**Author**  Default — · sShareAuthor8
Use a public alias only. Avoid personal information. Limit 96 UTF-8 bytes. Default empty.

**Export current settings**
Save a local JSON preset for sharing. No file is uploaded.

**Refresh community list**
Review the installed community files before choosing an index below.

**Community index**  Default 1 · iShareCommunity8 · 1 – 10
Choose the number shown in the latest community list. Default 1. [1-10]

**Preview community preset**
Check the selected community preset and scope without changing settings.

**Apply community preset**
Validate the selected file and apply only the chosen scope.

### Slots and recovery

**Duplicate user slot**
Copy the selected slot to the first available slot.

**Confirm slot to delete**  Default 0 · iShareDelete8 · 0 – 10
Match the selected user slot, then press Delete. Set to 0 to cancel. Default 0. [0-10]

**Delete selected user slot**
Delete the slot only if both numbers match. Current gameplay values stay unchanged.

**Load original defaults**
Restore original gameplay defaults from before the author's tuning.

### General

**Enable WOF**  Default 1 · bEnabled
Turn off to end WOF poses and return movement to the game. Default On.

**Sprint control**  Default 1 · UnifiedGraph · iSprintControl
Test virtual forward sprint. Use LegacyForward if a pose is missing. Default UnifiedGraph.

**Movement preset**  Default 2 · Full COD · iPreset
Keep game speeds, use a lighter or faster profile, or recall your saved speeds. Default Full COD.

**Speed control**  Default 1 · bSpeed
Use speed targets in FullWOFForward. Turn off for the previous model. Default On.

**Eight-way sprint**  Default 1 · bOmni
Allow sprinting outside the forward direction. Default On.

**Sprint animations**  Default 1 · bAnimation
Request weapon sprint poses. ObserveOnly mode keeps these off. Default On.

**Movement inertia**  Default 1 · bInertia
Use WOF speed ramps and turn effects. Tune them on page 05. Default On.

### Apply settings

Close the menu to apply changes at the next safe update.

**Reload settings**
Ask WOF to read the INI and saved MCM overrides again.

**Reset all pages**
Restore all WOF menu defaults, including your saved custom speeds.

**Reset this page**
Restore the defaults on page 01 only.

## 02. Movement speed

### Custom · Units per game second

Editing a speed selects Custom. Your saved values stay here across presets.

Keep Walk below Run, Run below Sprint and Sprint below Tactical sprint.

**Walk (u/s)**  Default 120 · iWalk · 50 – 250
Used in walk mode. Default 120 u/s. [50-250]

**Crouch (u/s)**  Default 160 · iCrouch · 50 – 300
Used while crouching. Default 160 u/s. [50-300]

**Aim down sights (u/s)**  Default 205 · iADS · 50 – 350
Aiming ends sprint. Default 205 u/s. [50-350]

**Run (u/s)**  Default 350 · iRun · 150 – 500
Keep above Walk and below Sprint. Default 350 u/s. [150-500]

**Sprint (u/s)**  Default 525 · iSprint · 300 – 750
Keep above Run. Default 525 u/s. [300-750]

**Tactical sprint (u/s)**  Default 635 · iTactical · 350 – 850
Keep above Sprint and enable on page 04. Default 635 u/s. [350-850]

### Preset targets

Light COD in slider order    110 / 140 / 175 / 290 / 470 / 560

Full COD in slider order    120 / 160 / 205 / 350 / 525 / 635

Vanilla keeps the game's ordinary movement speeds.

**Reset this page**
Restore the defaults on page 02 only.

## 03. Directional movement

**Multiplier mode**  Default 0 · Independent · iDirectionMode
Mirror uses right values on the left. Uniform uses Forward for all directions. Default Independent.

### Run and sprint scaling

**Gait profile**  Default 1 · Per gait · iRearMode
Choose one multiplier set for running and sprinting. Walk and ADS keep their settings. Default Per gait.

**Run rear (x)**  Default 0.80 · fRearRun · 0.5 – 1.2
Per-gait multiplier relative to base speed. Default 0.80 x. [0.5-1.2]

**Run rear diagonal (x)**  Default 0.90 · fRearRunDiagonal · 0.5 – 1.2
Per-gait multiplier relative to base speed. Default 0.90 x. [0.5-1.2]

**Sprint rear (x)**  Default 0.80 · fRearSprint · 0.5 – 1.2
Per-gait multiplier relative to base speed. Default 0.80 x. [0.5-1.2]

**Sprint rear diagonal (x)**  Default 0.90 · fRearSprintDiagonal · 0.5 – 1.2
Per-gait multiplier relative to base speed. Default 0.90 x. [0.5-1.2]

**Tactical rear (x)**  Default 0.80 · fRearTactical · 0.5 – 1.2
Per-gait multiplier relative to base speed. Default 0.80 x. [0.5-1.2]

**Tactical rear diagonal (x)**  Default 0.90 · fRearTacticalDiagonal · 0.5 – 1.2
Per-gait multiplier relative to base speed. Default 0.90 x. [0.5-1.2]

**Side multiplier (x)**  Default 1.00 · fSideGait · 0.5 – 1.2
Per-gait side speed for all three gaits. Default 1.00 x. [0.5-1.2]

**Blend between directions**  Default 1 · bSmoothRear
Use continuous angles in the per-gait profile. Default On.

### Legacy direction multipliers

**Forward (x)**  Default 1.0 · fForward · 0.5 – 1.2
Scale forward speed. Use 1.00 for the preset speed. Default 1.0 x. [0.5-1.2]

**Forward left (x)**  Default 1.0 · fForwardLeft · 0.5 – 1.2
Scale forward left speed. Use 1.00 for the preset speed. Default 1.0 x. [0.5-1.2]

**Forward right (x)**  Default 1.0 · fForwardRight · 0.5 – 1.2
Scale forward right speed. Use 1.00 for the preset speed. Default 1.0 x. [0.5-1.2]

**Left (x)**  Default 1.0 · fLeft · 0.5 – 1.2
Scale left speed. Use 1.00 for the preset speed. Default 1.0 x. [0.5-1.2]

**Right (x)**  Default 1.0 · fRight · 0.5 – 1.2
Scale right speed. Use 1.00 for the preset speed. Default 1.0 x. [0.5-1.2]

**Back left (x)**  Default 1.0 · fBackwardLeft · 0.5 – 1.2
Scale back left speed. Use 1.00 for the preset speed. Default 1.0 x. [0.5-1.2]

**Back right (x)**  Default 1.0 · fBackwardRight · 0.5 – 1.2
Scale back right speed. Use 1.00 for the preset speed. Default 1.0 x. [0.5-1.2]

**Backward (x)**  Default 1.0 · fBackward · 0.5 – 1.2
Scale backward speed. Use 1.00 for the preset speed. Default 1.0 x. [0.5-1.2]

**Reset this page**
Restore the defaults on page 03 only.

## 04. Sprint & tactical sprint

### Tactical sprint

Tactical sprint needs FullWOFForward and Speed control on page 01.

The first press starts normal sprint. Tune duration and AP on page 07.

**Enable tactical sprint**  Default 1 · bTactical
Use a short speed boost with the existing sprint pose. Default On.

**Activation**  Default 0 · Double tap · iActivation
Tap Sprint twice or press a second key while sprinting. Default Double tap.

**Double tap window (ms)**  Default 300 · iDoubleTapMs · 100 – 600
Real time between two presses. Holding a key counts once. Default 300 ms. [100-600]

**Extra key code (VK)**  Default 0 · iHotkey · 0 – 254
Windows virtual key. 0 clears the binding, 86 uses V. Check for conflicts. Default 0 VK. [0-254]

**Reset this page**
Restore the defaults on page 04 only.

## 05. Inertia

### Acceleration and braking

Enable inertia on page 01. Game collision and damping still apply.

**Sprint entry (ms)**  Default 120 · iAccelerationMs · 0 – 750
WOF ramp to sprint speed. Default 120 ms. [0-750]

**Sprint release (ms)**  Default 150 · iDecelerationMs · 0 – 750
Ramp down when you release Sprint but keep moving. Default 150 ms. [0-750]

### Speed retained on turns

**45° turn (x)**  Default 0.98 · fRetention45 · 0.5 – 1.0
Fraction retained through this turn. 0.90 keeps 90%. Default 0.98 x. [0.5-1]

**90° turn (x)**  Default 0.92 · fRetention90 · 0.5 – 1.0
Fraction retained through this turn. 0.90 keeps 90%. Default 0.92 x. [0.5-1]

**135° turn (x)**  Default 0.85 · fRetention135 · 0.5 – 1.0
Fraction retained through this turn. 0.90 keeps 90%. Default 0.85 x. [0.5-1]

**180° turn (x)**  Default 0.78 · fRetention180 · 0.5 – 1.0
Fraction retained through this turn. 0.90 keeps 90%. Default 0.78 x. [0.5-1]

**Turn braking (x)**  Default 1.0 · fTurnStrength · 0.0 – 1.0
0 removes turn braking. 1 applies the selected retention. Default 1.0 x. [0-1]

### Tactical transitions

**Tactical entry (ms)**  Default 120 · iTacticalInMs · 0 – 750
Ramp from normal to tactical sprint. Default 120 ms. [0-750]

**Tactical exit (ms)**  Default 150 · iTacticalOutMs · 0 – 750
Ramp back to normal sprint at the end of a boost. Default 150 ms. [0-750]

**Reset this page**
Restore the defaults on page 05 only.

## 06. Animation

### Sprint pose by direction

Enable animations on page 01. Disabling a pose leaves movement available.

**Forward**  Default 1 · bPoseForward
Request the game's forward sprint pose. Default On.

**Front diagonals**  Default 1 · bPoseFrontDiagonal
Add the sprint pose above directional footwork. Requires a compatible graph. Default On.

**Sides**  Default 1 · bPoseSide
Add the sprint pose above directional footwork. Requires a compatible graph. Default On.

**Rear diagonals**  Default 1 · bPoseRearDiagonal
Add the sprint pose above directional footwork. Requires a compatible graph. Default On.

**Backward**  Default 1 · bPoseBackward
Add the sprint pose above directional footwork. Requires a compatible graph. Default On.

### Upper body and transitions

**Upper body alignment**  Default 1 · bParentYaw
Reduce rotation passed from the lower body in supported poses. Default On.

**Correction strength (x)**  Default 1.0 · fPoseStrength · 0.0 – 1.0
0 removes the correction. 1 uses full strength. Default 1.0 x. [0-1]

**Alignment smoothing (ms)**  Default 100 · iPoseSmoothingMs · 0 – 200
0 and 100 skip extra smoothing. Animation blending stays active. Default 100 ms. [0-200]

**Forward bridge (ms)**  Default 100 · iForwardHandoffMs · 0 – 100
Keep the pose on short passes through Forward. Release still takes priority. Default 100 ms. [0-100]

**Reset this page**
Restore the defaults on page 06 only.

## 07. AP & stamina

### Sprint cost

Multipliers apply only to WOF charges. Free sprint effects stay free.

The engine still sets the cost when it owns forward sprint.

**WOF AP drain**  Default 1 · bAP
Charge AP during WOF-controlled sprint intervals. Default On.

**Normal sprint cost (x)**  Default 1.0 · fNormalAP · 0.25 – 2.0
Scale the underlying sprint cost. Default 1.0 x. [0.25-2]

**Tactical sprint cost (x)**  Default 1.8 · fTacticalAP · 1.0 – 3.0
Cost multiplier during a tactical sprint. Default 1.8 x. [1-3]

**After exhaustion**  Default 0 · Repress · iExhaustion
Release and press Sprint again, or allow a return after AP recovery. Default Repress.

### Tactical timing

**Max duration (s)**  Default 4.0 · fDuration · 0.5 – 15.0
Game seconds. The boost expires even with free AP. Default 4.0 s. [0.5-15]

**Cooldown (s)**  Default 5.0 · fCooldown · 0.0 – 30.0
Game seconds before you can trigger another tactical sprint. Default 5.0 s. [0-30]

**Reset this page**
Restore the defaults on page 07 only.

## 08. Compatibility

### Movement and combat

**ZK slide integration**  Default 1 · bZK
Share forward sprint eligibility when a supported ZK version is linked. Default On.

**Resume after combat**  Default 1 · bAutoResume
Resume when combat ends if you still hold movement and Sprint. Default On.

### Built-in safeguards

Third person only. External movement and game restrictions take priority.

The optional MWB file controls sprint FOV suppression.

WOF respects the existing game time multiplier.

**Reset this page**
Restore the defaults on page 08 only.

## 09. Diagnostics

### Recording

**Basic log**  Default 0 · bLog
Record WOF status and key events. Default Off.

**Movement CSV**  Default 0 · bCSV
Save movement states and coordinates for analysis. Default Off.

**High-resolution CSV**  Default 0 · bTransitions
Enable with Movement CSV to capture transitions in detail. Default Off.

### Detailed traces

**Animation**  Default 0 · bAnimationTrace
Trace pose entry and exit checks. Default Off.

**Speed**  Default 0 · bSpeedTrace
Trace speed requests, results and damping checks. Default Off.

**AP cost**  Default 0 · bAPTrace
Trace Endurance and free sprint calculations. Default Off.

**ZK integration**  Default 0 · bZKTrace
Trace sprint eligibility for ZK slides. Default Off.

Check the WOF session log under F4SE for applied settings.

**Reset this page**
Restore the defaults on page 09 only.

## 10. Sliding

WOF uses C. ZK uses crouch. Change the WOF key below if they overlap.

Requires ZK 1.4.0. Lower modes need local graphs and the MWB rule.

Tap the slide key while sprinting on land. You can let go once propulsion starts.

After a hitch, release sprint and C. Move on level ground for a recheck.

No low pose in controlled mode? Next forward press tests full-body only.

**Slide integration**  Default 1 · bSlides
Controls WOF integration only. ZK remains independent. Default On.

**Slide mode**  Default 4 · WOF controlled · iSlideMode
Diagnostic plays full body. Controlled adds propulsion to a lower body pose. Default WOF controlled.

**Slide key VK**  Default 67 · iSlideKey · 0 – 254
0 unbound, 67 C. Do not share the crouch key. Default 67. [0-254]

**ZK extra directions**  Default 0 · bSlideTicket
Offers sprint eligibility only. ZK chooses direction. Default Off.

**8-way lower layer**  Default 1 · bSlideOmni
Off limits attempts to forward. Full-body probes are forward only. Default On.

**Minimum sprint (s)**  Default 0.35 · fSlideMinimum · 0 – 1
Requires a preceding sprint receipt. Same-tick starts are excluded. Default 0.35 s. [0-1]

**Slide logging**  Default 0 · bSlideLog
Record attempts and exits in the main log and CSV. Default Off.

**High resolution CSV**  Default 0 · bSlideHigh
Keep continuous slide samples when transition CSV is enabled. Default Off.

### Slide style

**Slide preset**  Default 3 · Cinematic · iSlidePreset
Independent of run speed. Editing distance, timing or braking selects Custom. Default Cinematic.

Normal/tactical (m)  Realistic 3.5 / 4.5, Arcade 5 / 6.5, Full 7.5 / 9, Film 10 / 12

Timing, distance and brake sliders store Custom values. Changes apply next slide.

**Auto timing from distance**  Default 0 · bSlideAutoTime
Fit time to speed and braking. Safe limits can shorten or lengthen the slide. Default Off.

**Braking (%)**  Default 100 · iSlideBrake · 50 – 200
Adjust braking onset. Auto timing also refits slide duration. Default 100 %. [50-200]

**Slide AP scale (%)**  Default 100 · iSlideAPScale · 0 – 300
Scale WOF slide costs only. Both normal and tactical slides use this value. Default 100 %. [0-300]

**Scale by sprint speed**  Default 1 · bSlideScaleSprint
Use the normal sprint speed and the inheritance slider for normal slides. Default On.

**Scale by tactical speed**  Default 1 · bSlideScaleTactical
Use tactical sprint speed and the inheritance slider for tactical slides. Default On.

**Slide steering**  Default 0 · Locked · iSlideSteering
Locked preserves entry heading in world space. Look around freely. Default Locked.

**Check distance and time**
Close the menu for the DLL estimate. Terrain and actual launch speed still matter.

### Lower-body timing

Total time is entry plus normal or tactical glide plus recovery.

**Smooth slide entry**  Default 1 · bSlidePoseSmoothing
Lower the body gradually using the selected entry curve. Default On.

**Entry time (ms)**  Default 280 · iSlideEntryBlendMs · 100 – 500
Game time including anticipation. Input still responds immediately. Default 280 ms. [100-500]

**Anticipation (ms)**  Default 70 · iSlideAnticipationMs · 0 – 100
Time spent easing down, capped at half the total entry time. Default 70 ms. [0-100]

**Entry curve**  Default 2 · SmootherStep · iSlideEntryCurve
SmootherStep uses inertial easing instead when SlideInertialization is on (default). Default SmootherStep.

**Normal glide (ms)**  Default 950 · iSlideGlideMs · 200 – 2000
Time spent gliding between entry and recovery after a normal sprint. Default 950 ms. [200-2000]

**Tactical glide (ms)**  Default 1200 · iTacSlideGlideMs · 200 – 2500
Replaces the normal glide time when using the tactical profile. Default 1200 ms. [200-2500]

**Recovery time (ms)**  Default 320 · iSlideExitBlendMs · 100 – 500
Time to transition out of the low pose after either glide. Default 320 ms. [100-500]

### Lower layer only

**Continue on hip fire**  Default 1 · bSlideHip
Keep sliding on fire input. The game handles actual shots. Default On.

**Continue on ADS**  Default 1 · bSlideADS
Keep sliding while aiming. Never force weapon state. Default On.

**End on reload**  Default 0 · bSlideReload
End the slide when a reload begins. Reload input always takes priority. Default Off.

**Allow cancel**  Default 1 · bSlideCancel
Only the private layer can be cancelled. Full-body idles expire naturally. Default On.

**Earliest cancel (s)**  Default 0.20 · fSlideCancelTime · 0 – 0.8
Earliest allowed second press in game seconds. Default 0.20 s. [0-0.8]

**Cancel on jump**  Default 1 · bSlideJump
Pass jump through. Airborne motion always stops propulsion. Default On.

**Cancel on second press**  Default 1 · bSlideAgain
End the private slide with a second key press. Default On.

**Resume sprint**  Default 1 · bSlideResume
If off, release sprint before the next sprint. Default On.

### WOF physics trial

**Initial speed (u/s)**  Default 600 · fSlideInitial · 300 – 850
Full COD reference. Maximum 900 units per second. Default 600 u/s. [300-850]

**Sprint inheritance**  Default 1 · fSlideInherit · 0 – 1
1 scales with the sprint preset. 0 uses fixed speed. Default 1. [0-1]

**Normal target distance (m)**  Default 7.5 · fSlideTargetMeters · 2 – 15
Speed and time limit the reachable distance. Obstacles can shorten it. Default 7.5 m. [2-15]

**Cooldown (s)**  Default 0.4 · fSlideCooldown · 0.2 – 3
Game time lockout also applies after a cancel. Default 0.4 s. [0.2-3]

**End speed (u/s)**  Default 0 · fSlideEnd · 0 – 200
Stop propulsion early below this speed. Zero keeps the full curve. Default 0 u/s. [0-200]

**Steering limit (deg)**  Default 15 · fSlideLimit · 0 – 15
Maximum angle relative to entry direction. Default 15 deg. [0-15]

**Steering strength**  Default 0.25 · fSlideStrength · 0 – 1
Steering response without additional thrust. Default 0.25. [0-1]

### Tactical and AP

**Tactical profile**  Default 1 · bSlideTactical
Use the tactical curve during tactical sprint. Default On.

**Tactical speed (u/s)**  Default 720 · fTacSlideInitial · 350 – 900
Initial speed for tactical entries. Default 720 u/s. [350-900]

**Tactical target distance (m)**  Default 9.0 · fTacSlideTargetMeters · 3 – 20
Tactical speed and time limit the reachable distance. Default 9.0 m. [3-20]

**Tactical cooldown (s)**  Default 0.7 · fTacSlideCooldown · 0.2 – 3
Game seconds after a tactical slide. Default 0.7 s. [0.2-3]

**WOF slide cost**  Default 1 · bSlideAP
Controlled mode only. Independent of free sprint. Default On.

**Normal cost (AP)**  Default 20 · fSlideCost · 0 – 80
Once after the first normal slide write. Default 20 AP. [0-80]

**Tactical cost (AP)**  Default 30 · fTacSlideCost · 0 – 80
Once after the first tactical slide write. Default 30 AP. [0-80]

### WOF slide sound effects

The WOF mixer leaves game volume and native ZK slides unchanged.

Optional WAV folder   Data/Sound/FX/WOF/   ·   16-bit PCM

**Slide sound effects**  Default 1 · bSlideAudio
WOF playback requires both original WAV files from the installed ZK 1.4.0. Default On.

**Master gain**  Default 0.65 · fSlideMaster · 0 – 1
Multiplies each gain below. Set to zero to mute WOF slides. Default 0.65. [0-1]

**Ground impact**  Default 0.80 · fSlideHit · 0 – 1
Impact at the start of the slide. Default 0.80. [0-1]

**Ground friction**  Default 0.75 · fSlideMoving · 0 – 1
Adjust the sound of sliding across the ground. Default 0.75. [0-1]

**Equipment**  Default 0.45 · fSlideGear · 0 – 1
Plays only when you supply SlideEquipment.wav. Default 0.45. [0-1]

**Exit sound**  Default 0.65 · fSlideExit · 0 – 1
Plays only when you supply SlideExit.wav. Default 0.65. [0-1]

**Sound diagnostics**  Default 0 · bSlideAudioLog
Record slide sound starts and stops in diagnostics. Default Off.

**Reset this page**
Restore the defaults on page 10 only.

## 11. Procedural Animation

### Third-person motion

Choose presets, stage and automatic tests on page 13.

**Joint comparison**  Default 0 · Selected stage · iJointSet
Isolate one joint supported by the active stage. Default Selected stage.

**Detailed frame groups**  Default 0 · bMotionDetail
Capture adjacent samples during play and every evaluation during tests. Default Off.

### Visual Proof and shortcuts

**Cycle Showcase strength**  Default 0 · Off · iCycleKey65
Cycles 100%, 150%, 200%. Avoid conflicting keys. Default Off.

**Stop body motion**  Default 0 · Off · iEmergencyKey65
Cancels the proof and mutes body motion. Default Off.

**Slide recovery dashboard**  Default 0 · bSlideStatus65
See readiness, owner, last loss, recovery and pending input in third person. Default Off.

Turn off the sprint input and ownership HUDs on page 14 to see this panel.

Loss time uses log seconds. Recovery and remaining input time use ms.

**Start / cancel Visual Proof**
Stand still in Stage E with a drawn weapon. Compare lean, twist and shoulders. Move to cancel.

**Body A/B key**  Default 0 · Off · iBodyKey64
Toggle only body motion in third person. Change if another mod uses this key. Default Off.

**Visual Proof start / cancel**  Default 0 · Off · iProofKey
Stand still with a gun drawn. F10 may conflict with other mods. Default Off.

**Launch lean**  Default 1 · fStartGain · 0 – 1.5
Scale the initial acceleration response. Default 1. [0-1.5]

**Braking inertia**  Default 1 · fStopGain · 0 – 1.5
Adjust residual lean during braking. Default 1. [0-1.5]

**Lateral response**  Default 1 · fSideGain · 0 – 1.5
Scale lateral weight transfer. Default 1. [0-1.5]

**Turn response**  Default 1 · fTurnGain · 0 – 1.5
Adjust turn-induced twist. Default 1. [0-1.5]

**Cornering lean**  Default 1 · fCurveGain · 0 – 1.5
Lean into turns based on actual movement. Default 1. [0-1.5]

**Joint timing spread**  Default 1 · fPhaseGain · 0 – 1.5
Scale the differences in joint response times. Default 1. [0-1.5]

**Firing retention**  Default 0.05 · fFireRetain · 0 – 0.25
Retain motion within combat safety limits. Default 0.05. [0-0.25]

**Reload retention**  Default 0.04 · fReloadRetain · 0 – 0.25
Weapon alignment guards take priority. Default 0.04. [0-0.25]

**Slide body gain**  Default 1 · fSlideBodyGain · 0 – 1
Preserve the original masked animation. Default 1. [0-1]

**Torso limit**  Default 5.45 · fTorsoLimit · 1 – 5.45
Base limit in degrees at 100%. Scales up to twice this on the experimental graph. Default 5.45. [1-5.45]

**Actor-space XYZ calibration**  Default 1 · bXYZCalibration
Map rotation to each joint in B or higher. Turn off to compare the older calculation. Default On.

**Read back DLL status**
Close the menu to see stage, joints, channels, acceptance, cost and block reason.

**Restore original pose**
End any test and disable body motion. Other mods keep their own animation.

**Movement transition inertia**  Default 1 · bMotionTransitions
Ease residual rotation during transitions. Physical speed stays unchanged. Default On.

**Overall body motion strength**  Default 1.0 · fBodyStrength · 0 – 1.5
Editing selects Custom for body motion. Movement speeds stay unchanged. Default 1.0. [0-1.5]

**Acceleration lean**  Default 1 · bAccelerationLean
Model torso lean as forward speed builds. Default On.

**Deceleration lean**  Default 1 · bDecelerationLean
Model the body settling lower as movement slows. Default On.

**Directional lean**  Default 1 · bDirectionalLean
Model sideways lean from lateral speed and acceleration. Default On.

**Turn inertia**  Default 1 · bTurnInertia
Model torso rotation when direction changes. Default On.

**Shoulder inertia**  Default 1 · bShoulderInertia
Control shoulder lag in stage E. Default On.

**Head stabilization**  Default 1 · bHeadStabilization
Model a steadier head response. Camera direction stays under player control. Default On.

**ADS motion strength**  Default 0.08 · fADSMotionStrength · 0 – 1
Scale motion while aiming. Aim and weapon grip protection take priority. Default 0.08. [0-1]

**Recovery strength**  Default 1.0 · fRecoveryStrength · 0.25 – 2
Higher values slow the return to the original pose. 1 is normal time. Default 1.0. [0.25-2]

### Slide transitions

**Enable advanced inertialization**  Default 1 · bAdvancedInertialization
Smooth SmootherStep slide transitions independently of body motion. Default On.

**Slide transition strength**  Default 1.0 · fSlideTransitionStrength · 0 – 1.5
Adjust slide smoothing. Zero returns to the original curve. Default 1.0. [0-1.5]

### Individual joints

**Pelvis half-life (ms)**  Default 45 · iPelvisHalfMs · 25 – 150
Higher values slow the response of this joint. Default 45 ms. [25-150]

**Pelvis strength**  Default 1.0 · fPelvisGain · 0 – 1.5
Zero disables this joint's contribution. Safety limits remain in effect. Default 1.0. [0-1.5]

**Spine 1 half-life (ms)**  Default 60 · iSpine1HalfMs · 25 – 150
Higher values slow the response of this joint. Default 60 ms. [25-150]

**Spine 1 strength**  Default 1.0 · fSpine1Gain · 0 – 1.5
Zero disables this joint's contribution. Safety limits remain in effect. Default 1.0. [0-1.5]

**Spine 2 half-life (ms)**  Default 80 · iSpine2HalfMs · 25 – 150
Higher values slow the response of this joint. Default 80 ms. [25-150]

**Spine 2 strength**  Default 1.0 · fSpine2Gain · 0 – 1.5
Zero disables this joint's contribution. Safety limits remain in effect. Default 1.0. [0-1.5]

**Neck half-life (ms)**  Default 55 · iNeckHalfMs · 25 – 150
Higher values slow the response of this joint. Default 55 ms. [25-150]

**Neck strength**  Default 1.0 · fNeckGain · 0 – 1.5
Zero disables this joint's contribution. Safety limits remain in effect. Default 1.0. [0-1.5]

**Left clavicle half-life (ms)**  Default 95 · iLeftClavicleHalfMs · 25 – 150
Higher values slow the response of this joint. Default 95 ms. [25-150]

**Left clavicle strength**  Default 1.0 · fLeftClavicleGain · 0 – 1.5
Zero disables this joint's contribution. Safety limits remain in effect. Default 1.0. [0-1.5]

**Right clavicle half-life (ms)**  Default 95 · iRightClavicleHalfMs · 25 – 150
Higher values slow the response of this joint. Default 95 ms. [25-150]

**Right clavicle strength**  Default 1.0 · fRightClavicleGain · 0 – 1.5
Zero disables this joint's contribution. Safety limits remain in effect. Default 1.0. [0-1.5]

**Reset this page**
Restore the defaults on page 11 only.

## 12. Developer Test

### Safety and diagnostics

DirectBoneAllowed=0 in the plugin INI locks out both live joint options.

Testing suspends body motion. A saved request never starts a test at game launch.

**Stop and clear requests**
Turn off both requests and engage emergency disable. Close this menu to restore.

**Emergency disable**  Default 0 · bMotionEmergency
Clear both joint requests. Switch this off before enabling a new test. Default Off.

**Motion diagnostics**  Default 0 · bMotionDiagnostics
Enable logging on page 09. Check E6Pose in the text log for both test modes. Default Off.

### One selected joint

**Target bone**  Default 0 · SPINE1 · iBoneTarget
Only for the developer test. Does not change the body motion stage. Default SPINE1.

### One six-second test

**Test axis**  Default 0 · X · iBoneAxis
Select a local rotation axis for the single test. Default X.

**Test rotation (°)**  Default 2.0 · fBoneDegrees · -10 – 10
The sign selects rotation direction. Start with a small angle. Default 2.0 °. [-10-10]

**Start test**
Once third person is stable, settle 2s, turn 1s, hold 2s and return 1s.

**Restart test**
Run again even with the same joint and angle. Close the menu to apply.

**Pause / resume**
Pause or resume the requested test.

**Stop test**
End the test and return to the selected motion mode.

**Read back test status**
Close this menu to check the test phase and graph status.

**Reset this page**
Restore the defaults on page 12 only.

## 13. Procedural Motion Lab

### Gameplay

**Procedural motion**  Default 1 · bLabBody
Enable for pose tests. Default On.

**Motion mode**  Default 16 · WOF Signature · iBodyMode63
Signature applies 430%. Changing mode ends single-joint tests. Default WOF Signature.

**Joint stage**  Default 4 · E +Clavicles · iCalibratedStage
A uses Spine 1 X. B applies pelvis and spine XYZ on a verified graph. Default E +Clavicles.

500% is experimental. Joint and torso limits can reduce output.

**Live global gain**  Default 1 · bLabLive
When off, press Apply global gain. Default On.

**Global gain (%)**  Default 430 · iLabGlobal · 0 – 500
Switches to Custom when applied. Default 430 %. [0-500]

**Gain button step (%)**  Default 5 · iLabStep · 5 – 100
Step for the two buttons below. Default 5 %. [5-100]

**Increase global gain**
Range 0 to 500%.

**Decrease global gain**
Range 0 to 500%.

**Apply global gain**
Range 0 to 500%.

**Weapon weight influence**  Default 1 · bWeaponWeight
Use equipped gun weight for inertia. Missing data uses neutral scaling. Default On.

**Joint response offsets**  Default 1 · bLabPhase
Compare response timing. Default On.

**Response time**  Default 1 · fLabTiming · 0.5 – 1.5
Multiplier of baseline time. Default 1. [0.5-1.5]

**Joint damping**  Default 1 · fLabDamping · 0.5 – 1.5
Adjust damping. Default 1. [0.5-1.5]

**Cycle while playing**  Default 0 · bLabCycle
Cycle 100 to 500% in play. Default Off.

**Cycle interval (s)**  Default 20 · iLabCycleSec · 10 – 60
Gameplay cycle only. Default 20 s. [10-60]

**Motion HUD**  Default 0 · bBodyHUD
Shows requested angles and consumed channels. Use logs for measured rotations. Default Off.

**Lab notifications**  Default 0 · Korean · iLabLang
Language for lab messages. Default Korean.

**Status interval (s)**  Default 3 · iLabRefresh · 2 – 10
Uses the native notification area. Default 3 s. [2-10]

**Status placement**  Default 1 · Top right · iLabCorner
When PrismaUI is available. Default Top right.

**Status scale (%)**  Default 100 · iLabSize · 70 – 160
When PrismaUI is available. Default 100 %. [70-160]

**Status duration (s)**  Default 4 · iLabDuration · 1 – 10
When PrismaUI is available. Default 4 s. [1-10]

### Stationary tests

**Proof mode**  Default 0 · Compare 100/150/200 · iProofMode65
Close menu and stand still. Default 100/150/200.

**Isolated joint**  Default 0 · Pelvis · iProofJoint65
Zeros all other channels in isolated mode. Default Pelvis.

**Isolated local axis**  Default 0 · X · iProofAxis65
Local joint axis. Default X.

**Countdown**  Default 3 · iCountdown65 · 1 – 6
Game seconds after movement stops. Default 3. [1-6]

**Step duration factor**  Default 1 · fProofTiming65 · 0.5 – 2
Scales every trial duration equally. Default 1. [0.5-2]

**Visual Proof strength**  Default 1 · fProofGain · 0.25 – 1
Affects the standing test only. Default 1. [0.25-1]

**Repeats**  Default 1 · iLabRepeats · 1 – 5
Repeat selected proof. Default 1. [1-5]

**Observe with free camera**  Default 1 · bLabObserve
Orbit while stationary. Default On.

**Proof messages**  Default 0 · bLabHUD
Show step and strength. Default Off.

**Start selected test**
Takes effect once the menu closes.

**Cancel test**
Takes effect once the menu closes.

**Emergency stop**
Takes effect once the menu closes.

**Clear emergency stop**
Takes effect once the menu closes.

**Read status**
Takes effect once the menu closes.

No hotkey needed. Settings restore when the test ends.

### Absolute joint gains

**Independent joints**  Default 0 · bLabIndependent
Use these six absolute gains in place of global gain. Default Off.

**Link clavicles**  Default 1 · bLabSync
Use the left value for both sides. Default On.

**Pelvis gain (%)**  Default 200 · iLabPelvis · 0 – 500
Absolute to Showcase 100%. Default 200 %. [0-500]

**Spine 1 gain (%)**  Default 200 · iLabSpine1 · 0 – 500
Absolute to Showcase 100%. Default 200 %. [0-500]

**Spine 2 gain (%)**  Default 200 · iLabSpine2 · 0 – 500
Absolute to Showcase 100%. Default 200 %. [0-500]

**Neck gain (%)**  Default 200 · iLabNeck · 0 – 500
Absolute to Showcase 100%. Default 200 %. [0-500]

**Left clavicle gain (%)**  Default 200 · iLabLeft · 0 – 500
Absolute to Showcase 100%. Default 200 %. [0-500]

**Right clavicle gain (%)**  Default 200 · iLabRight · 0 – 500
Absolute to Showcase 100%. Default 200 %. [0-500]

**Copy global slider**
Applies to joint sliders only.

**Reset selected test joint**
Applies to joint sliders only.

**Reset all joints**
Applies to joint sliders only.

**Save joint bank**
Applies to joint sliders only.

**Load joint bank**
Applies to joint sliders only.

### Action multipliers

**Action multipliers**  Default 1 · bLabActions
Scale once, subject to safety limits. Default On.

**Walk (%)**  Default 100 · iGainWalk · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Run (%)**  Default 100 · iGainRun · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Sprint (%)**  Default 100 · iGainSprint · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Launch (%)**  Default 100 · iGainLaunch · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Stop (%)**  Default 100 · iGainStop · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Lateral (%)**  Default 100 · iGainLateral · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Reverse (%)**  Default 100 · iGainReverse · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Circle (%)**  Default 100 · iGainCircle · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Entry (%)**  Default 100 · iGainEntry · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Glide (%)**  Default 100 · iGainGlide · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Rise (%)**  Default 100 · iGainRise · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**ADS (%)**  Default 100 · iGainADS · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Fire (%)**  Default 100 · iGainFire · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Reload (%)**  Default 100 · iGainReload · 0 – 500
100% is neutral. Safety limits still apply. Default 100 %. [0-500]

**Reset this page**
Restore the defaults on page 13 only.

## 14. Movement Ownership

### Movement authority

**Control mode**  Default 3 · Managed Full · iOwnershipMode
Applies after the menu closes and the current action releases control. Default Managed Full.

Legacy keeps the previous path. Shadow compares decisions while Legacy writes.

Managed Slide controls slide propulsion. Managed Full also governs sprint and gait.

### Movement input buffer

Choose Managed Full above to use the regular and tactical sprint buffers.

**Enable sprint input buffer**  Default 1 · bSprintBuffer
Keep regular and tactical sprint requests during transitions only. Default On.

**Sprint buffer (ms)**  Default 150 · iSprintBufferMs · 0 – 500
Eligible presses start immediately. Set to 0 to disable buffering. Default 150 ms. [0-500]

**Tactical sprint buffer (ms)**  Default 150 · iTacticalBufferMs · 0 – 500
Applies when tactical sprint is enabled on page 04. Set to 0 to disable buffering. Default 150 ms. [0-500]

### Sprint input and reentry

**Recheck while Shift is held**  Default 1 · bSprintHoldRetry
Recheck held sprint and movement intent when the transition clears. Default On.

**Rapid sprint reentry**  Default 1 · bSprintRapid
Accept a quick new press once the previous sprint ends. Default On.

**Resume sprint after standing**  Default 1 · bSprintAfterSlide
Check held input after standing. Also enable Resume sprint on page 10. Default On.

**Log sprint reentry**  Default 0 · bSprintTrace
Log sprint input and retries. Enable the main log on page 09. Default Off.

**Show sprint input HUD**  Default 0 · bSprintHUD
Show input and time remaining in third person. Takes priority over ownership HUD. Default Off.

### Buffer presets

Apply to both sprint types. Use the sliders above to customize each one.

**Off (0 ms)**
Disable the buffer and set both windows to 0 ms.

**Responsive (100 ms)**
Enable the buffer and set both windows to 100 ms.

**Author's Preset (150 ms)**
Enable the buffer and set both windows to 150 ms.

**Relaxed (200 ms)**
Enable the buffer and set both windows to 200 ms.

**Extended (300 ms)**
Enable the buffer and set both windows to 300 ms.

### Diagnostics

**Show ownership HUD**  Default 0 · bOwnershipHUD
Show the current action, movement authority and recovery state in third person. Default Off.

**Log decision differences**  Default 0 · bOwnershipDiff
In Shadow mode, log disagreements between the legacy and managed paths. Default Off.

**Detailed ownership log**  Default 0 · bLeaseTrace
Record ownership and releases. Enable the main log on page 09. Default Off.

Page 11 shows the slide watchdog, generation, session and recovery counters.

**Save ownership snapshot**
Write one snapshot of current owners and blocking conditions to the log.

### Manual recovery

Select one action and close the menu. The latest request takes precedence.

**Recheck WOF movement**
Recheck sprint and slide eligibility when safe. Earlier inputs are not replayed.

**Stop slide and recheck**
Stop WOF sliding, request lower-body cleanup and recheck when safe.

**Recheck UnifiedGraph**
Recheck graph eligibility at the next safe sprint entry.

**Release WOF movement**
Release WOF movement while preserving engine and external actions.

**Reset this page**
Restore the defaults on page 14 only.

## 15. Dynamic Camera Studio

### Base camera

**Enable dynamic camera**  Default 1 · bCam7Enable
Enable third-person camera motion. Movement and body motion stay active. Default On.

**Motion preset**  Default 7 · Extreme 500% · iCam7Preset
Motion off keeps framing. Vanilla clears all camera changes. Default Extreme 500%.

**Custom strength (%)**  Default 500 · iCam7Custom · 0 – 1000
Changing this slider selects Custom. Zero restores vanilla. Default 500 %. [0-1000]

**Compare with E7.1.1 at 300%**  Default 0 · bCam7Legacy
Override the active preset with E7.1.1 at 300%. Turn off to resume Studio. Default Off.

**Clear camera corrections**
Stop any test and clear position and field-of-view corrections.

### Shoulder view

**Shoulder**  Default 1 · Right · iCam7Shoulder
Choose the camera side relative to the character. Default Right.

**Shoulder swap key**  Default 0 · Disabled · iCam7ShoulderKey
Choose a key unused by the game and other mods. Default Disabled.

**Auto shoulder experiment**  Default 0 · bCam7AutoShoulder
Try the other side after sustained camera compression near a wall. Default Off.

**Base distance (%)**  Default 100 · iCam7BaseDistance · 65 – 140
Scale the original camera distance before state modifiers. Default 100 %. [65-140]

**Base height**  Default 8 · iCam7BaseHeight · -25 – 40
Offset the pivot in game units. Negative values lower the camera. Default 8. [-25-40]

**Shoulder scale (%)**  Default 100 · iCam7BaseSide · 0 – 200
Scale the horizontal framing targets below. Default 100 %. [0-200]

### Framing by state

Adjust the page 19 preset here. Check aspect correction there for ultrawide screens.

**Explore side (%)**  Default 8 · iCam7IdleSide · 0 – 20
Set the intended character offset from the center of the screen. Default 8 %. [0-20]

**Explore distance (%)**  Default 100 · iCam7IdleDistance · 65 – 140
Set camera distance relative to your base framing. Default 100 %. [65-140]

**Weapon ready side (%)**  Default 12 · iCam7ReadySide · 0 – 20
Set the intended character offset from the center of the screen. Default 12 %. [0-20]

**Weapon ready distance (%)**  Default 95 · iCam7ReadyDistance · 65 – 140
Set camera distance relative to your base framing. Default 95 %. [65-140]

**Run side (%)**  Default 10 · iCam7RunSide · 0 – 20
Set the intended character offset from the center of the screen. Default 10 %. [0-20]

**Run distance (%)**  Default 105 · iCam7RunDistance · 65 – 140
Set camera distance relative to your base framing. Default 105 %. [65-140]

**Sprint side (%)**  Default 9 · iCam7SprintSide · 0 – 20
Set the intended character offset from the center of the screen. Default 9 %. [0-20]

**Sprint distance (%)**  Default 115 · iCam7SprintDistance · 65 – 140
Set camera distance relative to your base framing. Default 115 %. [65-140]

**Tactical sprint side (%)**  Default 8 · iCam7TacticalSide · 0 – 20
Set the intended character offset from the center of the screen. Default 8 %. [0-20]

**Tactical sprint distance (%)**  Default 120 · iCam7TacticalDistance · 65 – 140
Set camera distance relative to your base framing. Default 120 %. [65-140]

### Monitoring

**Show camera status**  Default 0 · bCam7HUD
Show observed camera level and last applied offset. Default Off.

**Camera detail log**  Default 0 · bCam7Detail
Enable logging on page 09 to record detailed camera samples. Default Off.

16 Tests / 17 Motion / 18 Combat / 19 Framing / 20 ADS / 21 Calibration

**Reset this page**
Restore the defaults on page 15 only.

## 16. Camera Proof

Enable a camera preset on page 15. Stand still in third person.

Choose a test and close the menu. Only the last request runs.

### Stationary tests

**Run all tests**
Test lateral, height and distance in order. Each test returns to baseline.

**A. Lateral position**
Move left, return to center, then test the right side.

**B. Height**
Rise, move down and return to the starting height.

**C. Distance**
Pull back, move closer, then return to the starting distance.

**Cancel and return**
End the test and return to the camera settings on page 15.

### Preset comparison

**Compare strengths**
Compare Off, 100, 200, 300, 500% and your custom strength.

### Position limits

Limits use game units. Walls can reduce actual displacement.

**Lateral limit**  Default 118 · iCam7LimitX · 0 – 150
Cap movement on this axis independently of camera strength. Default 118. [0-150]

**Distance limit**  Default 112 · iCam7LimitY · 0 – 145
Cap movement on this axis independently of camera strength. Default 112. [0-145]

**Height limit**  Default 52 · iCam7LimitZ · 0 – 70
Cap movement on this axis independently of camera strength. Default 52. [0-70]

**Extra collision guard**  Default 1 · bCam7Collision
Attenuate further near walls. Native collision is always active. Default On.

For details, enable logging on page 09 and camera detail on page 15.

**Reset this page**
Restore the defaults on page 16 only.

## 17. Motion and rhythm

### Movement response

**Lateral lag (%)**  Default 100 · iCam7Side · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Fore and aft lag (%)**  Default 100 · iCam7Forward · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Vertical response (%)**  Default 100 · iCam7Vertical · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Acceleration (%)**  Default 100 · iCam7Accel · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Braking (%)**  Default 100 · iCam7Stop · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Stop rebound (%)**  Default 100 · iCam7Rebound · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Corner response (%)**  Default 100 · iCam7Turn · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Motion distance (%)**  Default 100 · iCam7Distance · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

### Return curve

**Motion model**  Default 1 · Critical damping · iCam7Model
Select the response curve for following a moving target. Default Critical damping.

**Horizontal return (ms)**  Default 280 · iCam7HorizontalMs · 100 – 600
Reference return time. The active preset and weapon mass adjust it. Default 280 ms. [100-600]

**Vertical return (ms)**  Default 235 · iCam7VerticalMs · 100 – 600
Reference return time. The active preset and weapon mass adjust it. Default 235 ms. [100-600]

**Distance return (ms)**  Default 300 · iCam7DepthMs · 100 – 600
Reference return time. The active preset and weapon mass adjust it. Default 300 ms. [100-600]

**Stop return (ms)**  Default 220 · iCam7StopMs · 100 – 600
Reference return time. The active preset and weapon mass adjust it. Default 220 ms. [100-600]

### Movement rhythm

**Walking bob (%)**  Default 55 · iCam7WalkBob · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 55 %. [0-200]

**Running bob (%)**  Default 65 · iCam7Bob · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 65 %. [0-200]

**Sprint bob (%)**  Default 85 · iCam7SprintBob · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 85 %. [0-200]

**Tactical bob (%)**  Default 100 · iCam7TacticalBob · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Pelvis response (%)**  Default 100 · iCam7Pelvis · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Landing response (%)**  Default 100 · iCam7Landing · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Gait period (%)**  Default 100 · iCam7Period · 60 – 180
Scale the estimated gait period. Larger values slow the rhythm. Default 100 %. [60-180]

Roll output is disabled pending rotation and alignment verification.

**Reset this page**
Restore the defaults on page 17 only.

## 18. Combat and slides

### Combat camera

Set ADS framing and motion damping on page 20.

**Reload response (%)**  Default 100 · iCam7Reload · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Equipped weapon mass**  Default 1 · bCam7Weight
Use equipped instance weight for amplitude and recovery. Default On.

**Weapon mass influence (%)**  Default 100 · iCam7WeightInfluence · 0 – 100
Control how much weapon mass changes the response. Default 100 %. [0-100]

### Weapon response

The general setting also covers holstered weapons.

**General and unknown (%)**  Default 100 · iCam7GainGeneral · 0 – 200
Enable weapon mass to adjust the camera response for this group. Default 100 %. [0-200]

**Pistol (%)**  Default 100 · iCam7GainPistol · 0 – 200
Enable weapon mass to adjust the camera response for this group. Default 100 %. [0-200]

**Submachine gun (%)**  Default 100 · iCam7GainSMG · 0 – 200
Enable weapon mass to adjust the camera response for this group. Default 100 %. [0-200]

**Rifle (%)**  Default 100 · iCam7GainRifle · 0 – 200
Enable weapon mass to adjust the camera response for this group. Default 100 %. [0-200]

**Shotgun (%)**  Default 100 · iCam7GainShotgun · 0 – 200
Enable weapon mass to adjust the camera response for this group. Default 100 %. [0-200]

**Sniper rifle (%)**  Default 100 · iCam7GainSniper · 0 – 200
Enable weapon mass to adjust the camera response for this group. Default 100 %. [0-200]

**Heavy (%)**  Default 100 · iCam7GainHeavy · 0 – 200
Enable weapon mass to adjust the camera response for this group. Default 100 %. [0-200]

### Slide framing

**Slide camera**  Default 1 · bCam7Slide
Follow the actual slide progress through entry, glide and recovery. Default On.

**Slide side (%)**  Default 10 · iCam7SlideSide · 0 – 20
Set the intended character offset from the center of the screen. Default 10 %. [0-20]

**Slide distance (%)**  Default 115 · iCam7SlideDistance · 65 – 140
Set camera distance relative to your base framing. Default 115 %. [65-140]

**Slide drop**  Default 26 · iCam7SlideDrop · 0 – 55
Set the vertical drop during the slide in game units. Default 26. [0-55]

**Descent delay (ms)**  Default 70 · iCam7SlideDelay · 0 – 250
Delay camera tracking during this phase. Default 70 ms. [0-250]

**Rise delay (ms)**  Default 100 · iCam7RiseDelay · 0 – 250
Delay camera tracking during this phase. Default 100 ms. [0-250]

**Side inertia (%)**  Default 100 · iCam7SlideSideLag · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Glide stability (%)**  Default 65 · iCam7SlideStability · 0 – 100
Suppress more motion during the glide at higher values. Default 65 %. [0-100]

**Rise tracking (%)**  Default 100 · iCam7Rise · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

**Rise rebound (%)**  Default 100 · iCam7RiseBounce · 0 – 200
Set to zero to disable this component or adjust its relative strength. Default 100 %. [0-200]

### Dynamic FOV experiment

**Enable dynamic FOV**  Default 0 · bCam7FOV
Optional lens effect. Aiming retains native field of view. Default Off.

Values are in tenths of a degree. A value of 40 adds 4 degrees.

**Run FOV gain**  Default 15 · iCam7FOVRun · 0 – 60
Add to native FOV. Choose zero for no widening during this action. Default 15. [0-60]

**Sprint FOV gain**  Default 40 · iCam7FOVSprint · 0 – 70
Add to native FOV. Choose zero for no widening during this action. Default 40. [0-70]

**Tactical sprint FOV gain**  Default 55 · iCam7FOVTactical · 0 – 70
Add to native FOV. Choose zero for no widening during this action. Default 55. [0-70]

**Slide FOV gain**  Default 30 · iCam7FOVSlide · 0 – 70
Add to native FOV. Choose zero for no widening during this action. Default 30. [0-70]

**Reset this page**
Restore the defaults on page 18 only.

## 19. Camera Composition Studio

### Base framing

**Composition preset**  Default 8 · MWII Reference · iCam7Composition
Vanilla uses native framing. Vanilla+ adds motion. Custom lets you tune by state. Default MWII Reference.

**Character size (%)**  Default 100 · iCam7CharScale · 75 – 125
Raise for a larger character or lower for a wider view. Tune ADS on page 20. Default 100 %. [75-125]

**Match aspect ratio**  Default 1 · bCam7AspectAuto
Use height to keep a 16 by 9 center on wide screens. Disable to use the full width. Default On.

### Separate framing and motion

Set shoulder, base distance, height and horizontal offset on page 15.

Motion strength on page 15 leaves base distance and ADS zoom unchanged.

17 Inertia  /  18 Slides  /  20 ADS  /  21 Calibration and comparison

**Reset this page**
Restore the defaults on page 19 only.

## 20. ADS framing

### Over-the-shoulder aim

**ADS composition**  Default 2 · WOF Tactical · iCam7ADSComposition
Vanilla leaves aim to the game. Custom uses the distance, side and height below. Default WOF Tactical.

Scopes and special views retain camera control.

**Minimum ADS distance**  Default 100 · iCam7ADSMin · 45 – 220
Raise for more room. Floor is 90 with guard, 60 without. Walls take priority. Default 100. [45-220]

**ADS magnification (%)**  Default 100 · iCam7ADSZoom · 80 – 120
Raise to move closer within the distance limit. ADS FOV stays intact. Default 100 %. [80-120]

**ADS entry time (ms)**  Default 180 · iCam7ADSIn · 50 – 600
Lower for a faster move into aim. Mouse rotation stays immediate. Default 180 ms. [50-600]

**ADS exit time (ms)**  Default 240 · iCam7ADSOut · 50 – 600
Raise for a slower return to movement framing when you stop aiming. Default 240 ms. [50-600]

**ADS damping (%)**  Default 90 · iCam7ADS · 80 – 100
Raise to steady aim. At 90% damping, 10% of motion remains. At 100%, none remains. Default 90 %. [80-100]

**Protect visibility**  Default 1 · bCam7FramingGuard
Check framing with valid projections. Hard safety limits remain active when off. Default On.

### Custom ADS only

**Base ADS distance (%)**  Default 80 · iCam7ADSDistance · 65 – 115
Raise to show more of the character. Lower to approach within safety limits. Default 80 %. [65-115]

**ADS side offset (%)**  Default 16 · iCam7ADSSide · 0 – 20
Raise to shift the character farther from center. Choose shoulder on page 15. Default 16 %. [0-20]

**ADS height**  Default 0 · iCam7ADSHeight · -25 – 35
Positive values raise the view in game units. Negative values lower it. Default 0. [-25-35]

**Reset this page**
Restore the defaults on page 20 only.

## 21. Framing diagnostics

### Projection calibration

**Automatic framing**  Default 0 · bCam7Calibrate
Trim only at rest with verified lens and joint projections. Default Off.

**Use head position**  Default 1 · bCam7CorrectHead
Include the projected head in automatic framing. Default On.

**Use shoulder position**  Default 1 · bCam7CorrectShoulder
Include the midpoint between shoulders in automatic framing. Default On.

**Maximum correction**  Default 6 · iCam7CorrectionMax · 0 – 20
Limit automatic travel in game units. Lower to follow body motion less. Default 6. [0-20]

**Correction response (ms)**  Default 350 · iCam7CorrectionMs · 100 – 900
Raise to smooth out brief motion with a slower framing adjustment. Default 350 ms. [100-900]

**Framing dead zone (%)**  Default 2 · iCam7Deadzone · 0 – 10
Ignore errors below this share of screen height. Raise for a steadier view. Default 2 %. [0-10]

### Framing diagnostics

**Show projection data**  Default 0 · bCam7CompositionHUD
Show targets, projections, error, distance and FOV. A tilde marks estimates. Default Off.

**Compare framing**
Compare native, MWII, BO6 and current framing for 5 seconds each. Cancel on page 16.

**Reset this page**
Restore the defaults on page 21 only.

## 22. Camera calibration

### Video profiles

**Framing and dynamics**  Default 1 · MWII_Reference · iCam7Look74
Choose a look, then override framing on page 19. Adjust motion on page 15. Default MWII_Reference.

Enable pages 15 and 19. Turn off the E7.1.1 comparison.

**Reference ↔ calibrated**
Switch the selected family between reference and auto calibration.

**Try WOF Signature**
Try MWII combat framing and BO6 movement responses together.

### ADS transitions

**Hold shoulder through ADS**  Default 1 · bCam7PreventCenter
Keep the same shoulder through aim changes to reduce center crossings. Default On.

**ADS micro motion (%)**  Default 100 · iCam7ADSMicro · 0 – 100
At 100 retain up to 15% of micro motion in ADS. Zero disables it. Default 100 %. [0-100]

### Camera snapshot

One slot. Close and reopen the menu after saving or restoring.

**Back up and export settings**
Replace the Store74 bank in your MCM INI with current camera settings.

**Restore saved snapshot**
Load the saved camera settings if available. Body motion stays unchanged.

**Reset all camera pages**
Reset pages 15 to 27. The saved snapshot remains available.

**Reset this page**
Restore the defaults on page 22 only.

## 23. Micro motion and weight

### Rhythm and impulses

**Idle breathing (%)**  Default 100 · iCam7Breath · 0 – 200
Raise to increase idle breathing. Zero disables it. Default 100 %. [0-200]

**Lateral rhythm (%)**  Default 100 · iCam7MicroSide · 0 – 200
Raise to increase side-to-side motion. Zero disables it. Default 100 %. [0-200]

**Vertical rhythm (%)**  Default 100 · iCam7MicroUp · 0 – 200
Raise to increase vertical motion. Zero disables it. Default 100 %. [0-200]

**Footfall impulse (%)**  Default 100 · iCam7FootImpulse · 0 – 200
Raise to increase brief footfall impulses. Zero disables it. Default 100 %. [0-200]

**Impact recovery (ms)**  Default 150 · iCam7ImpactMs · 50 – 500
Increase to let motion linger longer after impact. Default 150 ms. [50-500]

Use page 17 for gait, 18 for weapon weight and 26 for shot impacts.

### Equipped mass response

Enable weight on page 18. Zero ignores mass for that response.

**Spring frequency (%)**  Default 100 · iCam7MassFrequency · 0 – 200
Raise to vary spring speed more with weapon weight. Default 100 %. [0-200]

**Damping ratio (%)**  Default 100 · iCam7MassDamping · 0 – 200
Raise to vary residual bounce more with weapon weight. Default 100 %. [0-200]

**Position lag (%)**  Default 100 · iCam7MassLag · 0 – 200
Raise to vary tracking lag more with weapon weight. Default 100 %. [0-200]

**Acceleration (%)**  Default 100 · iCam7MassAccel · 0 – 200
Raise to vary pullback under acceleration more with weapon weight. Default 100 %. [0-200]

**Deceleration (%)**  Default 100 · iCam7MassStop · 0 – 200
Raise to vary forward carry on braking more with weapon weight. Default 100 %. [0-200]

**Turn inertia (%)**  Default 100 · iCam7MassTurn · 0 – 200
Raise to vary inertia during turns more with weapon weight. Default 100 %. [0-200]

**Footfall response (%)**  Default 100 · iCam7MassFoot · 0 – 200
Raise to vary footfall impulses more with weapon weight. Default 100 %. [0-200]

**Recovery time (%)**  Default 100 · iCam7MassRecovery · 0 – 200
Raise to vary recovery time more with weapon weight. Default 100 %. [0-200]

**Reset this page**
Restore the defaults on page 23 only.

## 24. Bone camera lab

### Skeleton motion

**Bone motion preset**  Default 5 · Extreme 50% · iCam7BonePreset
Raise to follow more of the actor's pose. Off removes bone motion only. Default Extreme 50%.

**A/B comparison**  Default 3 · D Dynamics + bones · iCam7BoneMode
Enable a bone preset for C and D. Framing and body motion stay unchanged. Default D Dynamics + bones.

**Stop bone motion**
Disable only the bone layer. Keep the A/B mode and dynamics settings.

**Overall gain (%)**  Default 100 · iCam7BoneGain · 0 – 200
Raise to increase overall influence. Zero disables it. Default 100 %. [0-200]

**Lateral motion (%)**  Default 100 · iCam7BoneX · 0 – 200
Raise to increase side-to-side travel. Zero disables it. Default 100 %. [0-200]

**Depth motion (%)**  Default 100 · iCam7BoneY · 0 – 200
Raise to increase fore-aft travel. Zero disables it. Default 100 %. [0-200]

**Vertical motion (%)**  Default 100 · iCam7BoneZ · 0 – 200
Raise to increase vertical travel. Zero disables it. Default 100 %. [0-200]

**Rotation gain (%)**  Default 100 · iCam7BoneRotate · 0 – 200
Raise to increase reaction to joint rotation. Zero disables it. Default 100 %. [0-200]

**Gait response (%)**  Default 100 · iCam7BoneRhythm · 0 – 200
Raise to increase gait motion. Zero disables it. Default 100 %. [0-200]

**ADS damping (%)**  Default 100 · iCam7BoneADS · 0 – 100
In ADS retain up to 15% at zero damping. At 100 bone motion stops. Default 100 %. [0-100]

**High frequency filter (%)**  Default 50 · iCam7BoneFilter · 0 – 100
Increase to smooth out rapid motion and jitter. Default 50 %. [0-100]

**Position cap**  Default 30 · iCam7BoneLimit · 0 – 80
In tenths of a game unit. 30 allows up to 3 units. Default 30. [0-80]

**Roll preview cap**  Default 5 · iCam7BoneRoll · 0 – 15
In tenths of a degree. Caps the preview only. The screen stays level. Default 5. [0-15]

**Reset this page**
Restore the defaults on page 24 only.

## 25. Per-joint camera

Enable bone motion on page 24. Body animation stays unchanged.

### Pelvis

**Pelvis position (%)**  Default 100 · iCam7BonePosPelvis · 0 – 200
Raise to follow this joint's position more closely. Zero disables it. Default 100 %. [0-200]

**Pelvis rotation (%)**  Default 100 · iCam7BoneRotPelvis · 0 – 200
Raise to react more to this joint's rotation. Zero disables it. Default 100 %. [0-200]

### Spine 1

**Spine 1 position (%)**  Default 100 · iCam7BonePosSpine1 · 0 – 200
Raise to follow this joint's position more closely. Zero disables it. Default 100 %. [0-200]

**Spine 1 rotation (%)**  Default 100 · iCam7BoneRotSpine1 · 0 – 200
Raise to react more to this joint's rotation. Zero disables it. Default 100 %. [0-200]

### Spine 2

**Spine 2 position (%)**  Default 100 · iCam7BonePosSpine2 · 0 – 200
Raise to follow this joint's position more closely. Zero disables it. Default 100 %. [0-200]

**Spine 2 rotation (%)**  Default 100 · iCam7BoneRotSpine2 · 0 – 200
Raise to react more to this joint's rotation. Zero disables it. Default 100 %. [0-200]

### Neck

**Neck position (%)**  Default 100 · iCam7BonePosNeck · 0 – 200
Raise to follow this joint's position more closely. Zero disables it. Default 100 %. [0-200]

**Neck rotation (%)**  Default 100 · iCam7BoneRotNeck · 0 – 200
Raise to react more to this joint's rotation. Zero disables it. Default 100 %. [0-200]

### Left clavicle

**Left clavicle position (%)**  Default 100 · iCam7BonePosLeft · 0 – 200
Raise to follow this joint's position more closely. Zero disables it. Default 100 %. [0-200]

**Left clavicle rotation (%)**  Default 100 · iCam7BoneRotLeft · 0 – 200
Raise to react more to this joint's rotation. Zero disables it. Default 100 %. [0-200]

### Right clavicle

**Right clavicle position (%)**  Default 100 · iCam7BonePosRight · 0 – 200
Raise to follow this joint's position more closely. Zero disables it. Default 100 %. [0-200]

**Right clavicle rotation (%)**  Default 100 · iCam7BoneRotRight · 0 – 200
Raise to react more to this joint's rotation. Zero disables it. Default 100 %. [0-200]

**Reset this page**
Restore the defaults on page 25 only.

## 26. Gunplay Camera Lab

### Shot response

Close the menu to apply. Page 22 backs up all camera settings.

**Enable gunplay camera**  Default 1 · bCam7GunEnable
Turn off the camera impulse on firing. Weapon recoil stays unchanged. Default On.

**Gunplay preset**  Default 4 · Heavy Impact · iCam7GunPreset
Tactical softens shots. Heavy Impact adds weight. Use Legacy to compare with E7.4. Default Heavy Impact.

**Overall shot strength (%)**  Default 200 · iCam7ShotImpulse · 0 – 200
Raise to emphasize each shot. Zero removes the shot impulse. Default 200 %. [0-200]

**Vertical kick (%)**  Default 95 · iCam7GunVertical · 0 – 200
Increase for more upward camera travel on firing. Default 95 %. [0-200]

**Kickback (%)**  Default 160 · iCam7GunBack · 0 – 200
Increase to push the camera farther back on each shot. Default 160 %. [0-200]

**Lateral vibration (%)**  Default 100 · iCam7GunSide · 0 – 200
Increase side-to-side motion. Lower it for steadier framing. Default 100 %. [0-200]

**Roll preview strength (%)**  Default 120 · iCam7GunRoll · 0 – 200
Increase the calculated roll preview. The screen stays level. Default 120 %. [0-200]

**Impact absorption (%)**  Default 95 · iCam7GunAbsorb · 0 – 200
Raise to absorb more of the impulse. Lower for a sharper kick. Default 95 %. [0-200]

**Return speed (%)**  Default 90 · iCam7GunReturn · 25 – 200
Increase for a quicker return to the original framing. Default 90 %. [25-200]

**Downward rebound limit (%)**  Default 0 · iCam7GunDown · 0 – 100
Raise to allow more rebound below the resting height. Zero blocks it. Default 0 %. [0-100]

**Burst aftershock (%)**  Default 120 · iCam7GunTail · 0 – 200
Increase the residual movement after a burst. Default 120 %. [0-200]

**ADS shot damping (%)**  Default 45 · iCam7GunADS · 0 – 100
Increase to reduce camera impulses while aiming. Default 45 %. [0-100]

**Bone motion on firing (%)**  Default 100 · iCam7GunBone · 0 – 100
Retain more of page 24 bone motion during shots. Vertical movement is excluded. Default 100 %. [0-100]

**Reload response (%)**  Default 200 · iCam7GunReload · 0 – 200
Raise for a stronger camera response while reloading. Default 200 %. [0-200]

**Reset this page**
Restore the defaults on page 26 only.

## 27. Gunplay by weapon

### Weapon profile

**Weapon override**  Default 0 · Auto · iCam7GunOverride
Force a profile for unrecognized guns. Return to Auto when switching weapons. Default Auto.

### Shot strength per class

Anti-materiel rifles use sniper strength. Miniguns use heavy weapon strength.

**Unclassified weapons (%)**  Default 130 · iCam7GunGeneral · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 130 %. [0-200]

**Pistols (%)**  Default 120 · iCam7GunPistol · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 120 %. [0-200]

**Submachine guns (%)**  Default 125 · iCam7GunSMG · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 125 %. [0-200]

**Assault rifles (%)**  Default 140 · iCam7GunAssault · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 140 %. [0-200]

**Shotguns (%)**  Default 200 · iCam7GunShotgun · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 200 %. [0-200]

**Sniper rifles (%)**  Default 155 · iCam7GunSniper · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 155 %. [0-200]

**Machine guns (%)**  Default 130 · iCam7GunMG · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 130 %. [0-200]

**Heavy weapons (%)**  Default 135 · iCam7GunHeavy · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 135 %. [0-200]

**Battle rifles (%)**  Default 160 · iCam7GunBattle · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 160 %. [0-200]

**Energy weapons (%)**  Default 80 · iCam7GunEnergy · 0 – 200
Scale this class only. At 100 keep the preset strength. Zero removes the impulse. Default 80 %. [0-200]

**Reset this page**
Restore the defaults on page 27 only.
