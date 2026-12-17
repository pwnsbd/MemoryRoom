# MemoryRoom: interaction proposal (VR/AR interaction voice)

Overnight design table, 2026-12-16. Author: the VR/AR interaction developer voice.
Read with the artist, sound and architecture proposals in this folder. Each section ranks its options and marks **one TONIGHT pick**. Every number is a starting value. Each becomes a `UPROPERTY(EditAnywhere, Category="Tuning|...")` tunable, because nobody can test in a headset tonight.

Guiding idea: **your hands do what they do with a real shoebox of prints.** You reach, take, bring the print close, tilt it to the light, hand it back. There are no buttons to learn, only one verb per intent, and that verb works in every space.

---

## 0. What exists and what this builds on

- `UMemoryRoomSelectionComponent` (Source/MemoryRoom/MemoryRoomSelectionComponent.h) already does laser hover, `GrabHoveredPhoto(Hand)` and `ReleaseGrabbedPhoto(Hand)`, and owns the pointer visuals. **The plan below adds a hand-input front end that calls these same functions.** Controllers and hands then share one grab path; we never fork it.
- `AMemoryRoomManager::NotifyPhotoGrabbed(WorldLocation)` already exists. Keep it as the single "photo taken" signal, which sound and haptics both listen to.
- ISDK (Plugins/MetaXRInteraction) is present. Relevant classes, found with a class-name grep:
  - Rig: `UIsdkHandRigComponentLeft/Right`, `UIsdkRayInteractionRigComponent`, `UIsdkGrabInteractionRigComponent`, `UIsdkPokeInteractionRigComponent`, `UIsdkHandVisualsRigComponent`
  - Ray + pinch: `UIsdkRayInteractor` + `UIsdkRayInteractable`, `UIsdkRayGrabDetector`, pointer pose via `UIsdkIHandPointerPose`
  - Distance grab / summon: `UIsdkDistanceGrabDetector` + `UIsdkPullToHandGrabMotion` (this is literally "photo flies to the hand")
  - Near grab: `UIsdkHandGrabDetector`, `UIsdkGrabbableComponent`, `UIsdkGrabberComponent`, `UIsdkHandGrabPose`, transformers `UIsdkGrabFreeTransformer` / `UIsdkOneGrabTranslateTransformer`
  - Pinch recognition: `UIsdkHandFingerPinchGrabRecognizer`, `UIsdkHandPalmGrabRecognizer`, `UIsdkHandPoseDetectionProfile`
  - Poke: `UIsdkPokeInteractor`, `UIsdkPokeInteractable`, `UIsdkPokeButtonVisual`
  - Joint data: `UIsdkFromOpenXRHandDataSource` (OpenXR joints into ISDK), `UIsdkHandDataSource`, `UIsdkSyntheticHand`; PIE stub `UIsdkPieStubHandDataSource`
  - Audio hook: `UIsdkGrabbableAudio`
- Project lessons that constrain this: reproduce SDK wrist solves rather than guessing offsets; fold held inputs into one press; never trust editor-world renders for feel. See section 7 for the risk call.

---

## 1. Interaction grammar (same verbs in Meadow, Album Room, and any later space)

| Verb | Controllers | Bare hands | What the photo does | Notes |
|---|---|---|---|---|
| **Aim** | Laser from the controller aim pose (existing) | Soft ray from the estimated shoulder through the pinch point. The beam is drawn only after 150 ms of dwell on a target; otherwise a faint dot shows on the target | Hovered photo lifts 1.5 cm toward you, scales 1.03x, rim brightens | The hover lift is the "I see you" cue on both input types |
| **Take (far)** | Point + **grip** (existing) | Point + **pinch** (index-thumb) | Summons to the hand: an arc flight of 320 ms, ease-out, with a slight 8° flutter | One verb, "take". Trigger is NOT used for take, which keeps the grip semantic |
| **Take (near)** | Grip within 12 cm of a photo | Pinch within 6 cm of a photo edge (or 12 cm of the face center) | Attaches at the pinch point. There is no flight; it is just picked up | Near wins over far whenever both qualify |
| **Hold / inspect** | Held at the grip with the print-feel spring (section 2) | Held at the pinch point, edge-on like a real print | Slight tilt toward the eyes, paper flex, contact shadow | |
| **Resize** | Second grip on the same photo, then spread or squeeze | Second-hand pinch on the same photo, then spread or squeeze | Scale = ratio of hand distance, clamped 0.5x to 3x | Rank 2: build after tonight. It must not block anything else |
| **Let go** | Release grip | Open pinch | **Goes home**: hovers for a 600 ms grace period, then drifts back to its vine/album slot in 700 ms | Default is "hand it back". Nothing ever falls on the floor |
| **Place in space** | Release while nearly still (<0.15 m/s) and held at more than 35 cm from the head | Same | Stays where you left it, settles (section 2), and gently turns to face you | It feels like pinning a print in the air. The 600 ms grace period tells this apart from "let go" |
| **Throw to enlarge** | Flick up and release | Flick up and open the pinch | Flies along the throw, unfurls to a big picture 2.5 to 3.5 m away, faces you | Thresholds are in section 4 |
| **Pull back to return** | Grip the big picture (far or near), pull toward yourself 20 cm or more | Pinch it, pull toward yourself 20 cm or more | Shrinks and flies home to its album or vine slot (600 ms) | It feels like reeling a kite in |
| **Press** (3D button, lantern, etc.) | Point + trigger, or a physical touch with the controller tip | Poke with the index finger | Pressed 1.2 cm, then release click | Poke is used only for diegetic buttons |
| **Summon keepsake** (album / menu) | Existing menu button (Y) | **Palm up + pinch held for 400 ms**, with no target under the ray | The album/keepsake rises into the lap from below | Palm-up pinch can't be confused with the take pinch (section 3) |

Ranked alternatives considered for "let go":
1. **TONIGHT: go home by default, place-in-space by a deliberate still release.** It is forgiving: a dropped photo is never lost, which matches a memory app.
2. Always stay where released (Vision Pro windows behave this way). It clutters the Meadow within a minute.
3. Fall with physics. Fun once, then annoying when seated.

---

## 2. "Feels like a real print": concrete mechanics

Ranked by value per hour of work. The TONIGHT set is items 1 to 5 and 7. All values are tunables.

1. **Edge grip, not a center weld (TONIGHT).** Hold the photo by its **bottom edge, 1.5 cm in from the border, offset 30% from center toward the thumb side**, so it stands up above the hand like a print held between thumb and finger. Controllers use the same edge, anchored at the grip's pinch-equivalent point (thumb rest), 4 cm forward of the grip pose.
2. **Weight and lag at the wrist (TONIGHT).** The photo follows the target through a critically damped spring, not a hard attach.
   - Position: half-life **35 ms** (spring k = 600 s⁻², damping ratio 1.0). This is tight enough to never feel laggy and loose enough to read as mass.
   - Rotation: half-life **60 ms**, with slerp toward the target. The bottom edge leads and the top edge trails, which feels like real inertia.
   - Clamp: positional lag never exceeds 4 cm (teleport-snap beyond 25 cm).
3. **Tilt toward the eyes (TONIGHT).** Blend 25% of the hand rotation toward "face the HMD", capped at **12°** extra. Above 70° of hand roll, stop helping, because the user is deliberately turning it over. **Back of the print**: when turned over past 100°, show a paper back with a pencilled date (artist).
4. **Paper flex on fast moves (TONIGHT, material only).** A vertex-shader bend parameter `FlexAmount` driven by hand angular speed plus linear speed:
   - `target = clamp(0.4 * |ω| rad/s + 0.6 * |v| m/s, 0, 1)` sets a curl of up to **6°** along the long axis. The free top edge bends away from the motion direction.
   - It goes through a spring: k = 180 s⁻², damping ratio 0.35 (underdamped, one soft wobble, then still in about 300 ms).
   - Big pictures (throw-enlarged) use 1.5° max, because big prints are stiffer and look card-mounted.
5. **Contact shadow (TONIGHT).** A soft blob shadow (translucent decal-like quad, 0.25 opacity, 2.5 cm blur) on the hand mesh under the print, and on the album page when a photo hovers above it. The shadow scales with height: fully dark at 0 cm, gone at 15 cm. This is the cheapest "it's real" cue we have.
6. **Pickup peel.** From the album page, the photo peels from the pinched corner first. The corner lifts 2 cm over 120 ms, then the whole print lifts. Rank 2 (album only).
7. **Soft settle when placed (TONIGHT).** When placed in space or returning home: an overshoot to **3% past the target** and back, total **220 ms**, with a 1.0 cm drop and recovery (a "lands on air" feel), plus a rotation settle of 2°. One haptic tick and one paper-tap sound at the settle midpoint.
8. **Summon flight.** An arc path (apex 15 cm above the straight line), 320 ms, ease-out-cubic. It spins 0 to 8° about its long axis, damped, so it arrives facing the palm. A paper "whff" sound starts at 0 ms. The 45 ms spring takes over on arrival with no snap.
9. **Haptic tick on pickup.** Section 6. Hands get the sound cue instead (sound voice).
10. **Hand pose.** On hands, show nothing artificial, since real fingers are already visible. On controllers, blend the Meta hand to a thumb-on-edge pinch pose (`UIsdkHandGrabPose` style) over 80 ms. Rank 3: the existing hands are fine tonight.

---

## 3. Robust pinch detection

### 3.1 Source of truth for joints, ranked
1. **TONIGHT: `UHeadMountedDisplayFunctionLibrary::GetMotionControllerData(World, Hand, FXRMotionControllerData&)`.** It is stock UE with the OpenXR hand tracking plugin (XR_EXT_hand_tracking). It gives `HandKeyPositions/Rotations/Radii` indexed by `EHandKeypoint` (Palm, Wrist, ThumbTip, IndexTip, IndexMetacarpal, IndexProximal ...), plus `bValid`, `TrackingStatus` and `DeviceVisualType == Hand`. There is no plugin coupling, and the logic layer can be fed synthetic data. (UE 5.3+ also has `GetHandTrackingState`, which is equivalent; use whichever compiles in 5.9.)
2. ISDK `UIsdkFromOpenXRHandDataSource` + `UIsdkHandFingerPinchGrabRecognizer` + `UIsdkIHandPointerPose`. Meta's tuned pinch and pointer pose are better on paper, but adopting them means adopting the ISDK rig (the hand-placement history in this project says that is risky to wire blind). **Recommend it for week 2**, behind the same interface, A/B'd by Pawan in the headset.
3. XR_EXT_hand_interaction / XR_FB_hand_tracking_aim (runtime pinch strength + aim pose via the Enhanced Input hand-interaction profile). This is the best signal on Quest because the runtime computes it, but exposure in UE 5.9 stock OpenXR is uncertain. **NEEDS HEADSET** to confirm the paths fire; keep it as an optional input to the recognizer (`RuntimePinchStrength`, `RuntimeAimPose`, valid flags).

### 3.2 Pinch state machine (pure logic; one per hand)

States: `NoHand → Open → PinchCandidate → Pinched → ReleaseCandidate → Open`, plus `HeldLost` (see 3.4).

- Distance `d = |ThumbTip − IndexTip| − (ThumbRadius + IndexRadius)` (surface gap, not center gap). If radii are missing, use d = tip distance − 1.6 cm.
- Hand-size normalisation: `scale = |Wrist − IndexProximal| / 9.5 cm`, clamped 0.8 to 1.25. All thresholds are multiplied by `scale`.
- **Start:** `d < 1.0 cm` (about 1.5 cm tip-center distance) held for **2 consecutive frames AND ≥ 25 ms**.
- **Release:** `d > 2.5 cm` (about 3 cm tip-center) held for **≥ 50 ms**. The hysteresis band of 1.0 to 2.5 cm is where it holds, so pinched prints don't chatter.
- If a runtime pinch strength is available: start at strength ≥ 0.85, release at ≤ 0.45, with the same timings. Take the **OR** for start and the **AND** for release (generous to start, sticky to keep).
- Velocity guard: ignore a pinch start if the index tip is moving > 1.2 m/s (a flailing hand, not a pinch).
- Confidence guard: if `TrackingStatus != Tracked` or the joint radii collapse to 0, do not start a pinch; a held pinch goes to `HeldLost`.
- Debounced output events: `PinchBegan`, `PinchEnded`, a continuous `PinchStrength01 = 1 − saturate((d − 1.0)/(4.0 − 1.0))` for visual feedback (the ray dot shrinks as you close the pinch), and `bIsPinched`.

### 3.3 Pointing ray, ranked
1. **TONIGHT: estimated shoulder → pinch-knuckle ray**, as Meta does. It is stable because the arm moves the ray, not the fingers.
   - Shoulder estimate: HMD position, then down 15 cm (world Z), back 8 cm along HMD yaw-forward, and ±17 cm lateral along HMD yaw-right (sign per hand). Yaw only, so head pitch doesn't swing the shoulder.
   - Ray point on the hand: the midpoint of `ThumbProximal` and `IndexProximal` (knuckles). Do not use the tips, which move during the pinch.
   - Direction = normalize(handPoint − shoulder). Origin drawn at handPoint + 3 cm forward.
   - Smoothing: **One-Euro filter** on direction, minCutoff 1.2 Hz, beta 0.6, dCutoff 1.0 Hz. It is calm when still and responsive on sweeps.
   - **Pinch rewind (anti "Heisenberg" dip):** keep a 150 ms ring buffer of ray directions; at `PinchBegan`, select using the ray from **80 ms earlier**. Closing the pinch tilts the hand, and this undoes that drift. This is the single biggest accuracy gain for point + pinch.
   - Target acquisition: cone-cast 3.5° half-angle, choosing the photo closest to the ray axis (angular), with sticky hover: the current target keeps priority unless another is 1.5° closer. Very few misses at 4 m on a 40 cm print.
2. Runtime aim pose (XR_FB_hand_tracking_aim), if exposed. Use the same filter and rewind.
3. Wrist-forward ray. It is jittery and points into the floor when relaxed. Rejected.

Hands don't show a permanent laser (this keeps the Meadow clean). Show a soft dot on the hovered photo plus the hover lift; a faint 40%-alpha beam fades in only after 150 ms of dwell or while pinched. Hide hand rays entirely when the palm faces the head (dot > 0.5), so a relaxed hand doesn't select things.

### 3.4 Tracking loss while holding a photo (`HeldLost`)
- 0 to **400 ms**: freeze the photo at its last smoothed pose, extrapolate 0 velocity, show nothing alarming.
- If the hand returns within 400 ms and `d < 2.5 cm`: resume the hold, blending back with the spring (no snap).
- If the hand returns open, or at 400 ms with no hand: treat it as **"let go"**. The photo hovers in place for 1.5 s (in case the hand reappears and pinches it again), then goes home. It never falls and never vanishes.
- If both hands are lost at once (hands out of view, user looking away): same rule, but with an 800 ms grace.

### 3.5 Palm-up summon gesture
- Palm normal · (HMD position − palm) > **0.6** (palm faces the eyes), hand below eye level, the ray hits no photo, pinch held **400 ms**, hand moved < 5 cm during the hold.
- Fire once per pinch (held-input fold, see the project lesson on the Y button). Pinching again with palm up while the keepsake is open closes it.

---

## 4. Album gestures

Album setup (for the artist and architect): the album sits on the lap/lectern **45 cm forward, 30 cm below eye height, tilted 30° toward the user**, spread size about 60 × 40 cm. 4 photos per page, 2 pages per spread.

### 4.1 Page flip, ranked
1. **TONIGHT: brush swipe across the page.** Like flicking a real page.
   - Zone: a box over the right (forward) or left (back) page, from 0 to 5 cm above the paper, inset 2 cm from the edges.
   - Trigger: the index or middle fingertip is in the zone, lateral velocity along the page's horizontal axis **≥ 0.35 m/s**, lateral travel **≥ 8 cm within 300 ms**, and velocity off-axis (vertical) < 0.6 × lateral. Right to left = next, left to right = previous.
   - Do not flip while pinching (a pinch on the page means "pick").
   - Flip animation: 450 ms page curl. Riffle: another swipe within 250 ms of a flip queues the next flip at **180 ms per page**, up to 6. This is "flipping through memory": faces strobe past, with a soft paper flutter (sound).
   - Cooldown: 120 ms after a flip ends, to stop double flips from the return stroke.
2. Pinch the page corner and drag. The page follows the hand (progress = hand travel / page width); release past 45% or with > 0.25 m/s completes, otherwise it falls back. This is the most tactile, and it's the week-2 upgrade on top of 1 (they coexist: corner pinch = drag, open-hand brush = swipe).
3. Poke arrows on the page edge. Reliable but un-magical; keep only as the accessibility fallback.

Controllers: **thumbstick flick** left/right (> 0.7 deflection, re-arm below 0.3) flips; point + trigger dragging across the page behaves like a brush; riffle by holding the stick (one page per 350 ms).

### 4.2 Pick from page
- Near pinch on a photo in the page (pinch point within 3 cm of the photo surface, inside its rect + 1 cm), then peel (2.6) and hold. Far point + pinch also works if the album is out of reach.
- Controllers: grip near a photo (12 cm), or point + grip.
- The empty slot keeps a pale paper-shadow rectangle, so the eye knows where it lives.

### 4.3 Throw up to enlarge
- Velocity = least-squares slope of hand positions over the **last 100 ms before release, excluding the final 20 ms** (pinch-open jitter).
- **Throw if** speed ≥ **1.1 m/s** AND elevation angle of velocity ≥ **25°** above horizontal AND upward component ≥ 0.5 m/s AND the photo was held ≥ 250 ms. A slower upward toss (0.6 to 1.1 m/s, ≥ 40°) also counts, because seated players can't throw hard.
- Result: the photo follows the throw direction for 250 ms, decelerates, and unfurls to **1.6 m wide** at a distance clamped to **2.5 to 3.5 m** along the throw's yaw. It is placed at eye height + 0.3 m, turns to face the user, 700 ms in total, ending with the settle (2.7). Max 3 big pictures; a 4th sends the oldest home.
- Anything else on release = "let go" (goes home) or "place in space" (section 1).

### 4.4 Pull back to the album
- Grab the big picture (point + pinch/grip, or near pinch on its frame edge).
- **Return if** the grab point moves toward the head (projected onto the head→photo direction) by **≥ 20 cm**, or at a speed **≥ 0.8 m/s** toward the head over 10 cm or more. While pulling, the picture shrinks proportionally (it previews the action), and the album slot glows faintly. Below the threshold on release: it springs back to its spot (a cancel).
- On trigger: release haptic, then the picture shrinks and arcs to its slot in 600 ms and drops in with a settle. The page flips to the right spread if needed (riffle at 180 ms per page).
- Controllers: identical, using grip.

### 4.5 3D button on 3D photos
- A small rounded pill (4 × 2 cm, 1 cm deep) attached at the lower-right corner of the big picture, 2 cm proud of the surface. It is visible only on photos with depth data.
- Hands: poke (`UIsdkPokeInteractable` style). Hover at 3 cm, press at 1.2 cm travel, release at 0.6 cm. Controllers: point + trigger.
- Toggles flat ↔ 3D with a 400 ms parallax "breathe". **NEEDS HEADSET** for press-depth feel.

---

## 5. Spatial menu: interacting with the environment

The rule for the artist's diegetic objects: **discrete choices = press or pick up; continuous = grab and turn; sending something away = put it in a place.**

Ranked mappings for the likely objects:
1. **TONIGHT: Lantern = time of day.** The baked views are discrete (Morning, Night ...), so: **pinch/grip the lantern** (near or far) to cycle to the next view. Preview: while holding the lantern for 300 ms, the lantern's own flame shows the next look; release commits. Continuous "turn the lantern wick" is ranked 2, valid only if the architect makes lighting blendable.
2. **Album / keepsake box = choose album or space.** Pick up an album spine from a short shelf and lay it on the lap; it opens. Placing it back closes it.
3. **Door / gate / path stones = change space** (Meadow ↔ Album Room). Poke a stone or step-point at it; confirm by holding 600 ms (no accidental travel).
4. **Seed pod / dandelion = shuffle or "show me another day".** Pinch and blow-flick it (a throw gesture) to scatter the vine to a new photo set. Delight item, rank 3.
5. A floating glass panel stays only as the hidden escape hatch (long-press the Y button), never in the default flow.

Every object gets the same hover language as photos (1.5 cm lift, rim light) so the user learns "glowing when looked at = touchable" once.

### First-run instructions: 3 beats, completion-gated
A translucent **ghost hand** (or ghost controller, matching the active input) demonstrates. There is one short line of type (2.2 cm cap height at 1 m) and no panels. Each beat advances only when the user does it, so nobody reads, they just copy.
1. **"Point, and pinch."** The ghost hand points at the nearest photo and pinches; the photo flies to the ghost. Waits for the user's first take.
2. **"Let go, and it finds its way home."** The ghost opens its hand and the photo drifts back. Waits for the first release.
3. **"Palm up, pinch, for your album."** (Controllers: "Press Y for your album.") Waits for the summon.
- The ghost repeats after 8 s of inactivity. Doing the gesture early skips the beat. After beat 3: "That's all." It fades in 1.5 s, saves `bOnboardingDone`, and is re-playable from the keepsake.
- Throw-to-enlarge and pull-back are taught **in context**, the first time a photo is held in the Album Room for 3 s: a subtle ghost flick upward, shown once.

---

## 6. Controller haptics (minimal, tasteful)

Master scale `HapticGain = 0.6` (tunable; 0 turns everything off). Hover haptics default OFF. Frequency is 0 to 1 per UE `SetHapticsByValue`. Quest Touch Plus mostly ignores frequency over OpenXR, so the feel comes from amplitude × duration. Implement as `UHapticFeedbackEffect_Curve` assets, or `SetHapticsByValue` + timer stop.

| Event | Amplitude | Freq | Duration | Shape / note |
|---|---|---|---|---|
| Hover enters a photo (optional, off by default) | 0.06 | 0.3 | 10 ms | Single tick |
| Take (far): flight starts | 0.18 | 0.5 | 18 ms | Tick |
| Photo arrives in hand | 0.40 | 0.6 | 28 ms | Soft "catch", falls to 0 over the last 15 ms |
| Near pickup (peel from page) | 0.30 | 0.6 | 22 ms | Tick |
| Let go (sends home) | 0.10 | 0.4 | 15 ms | Faint |
| Photo settles home / placed in space | 0.15 | 0.5 | 18 ms | Fired at the settle midpoint (about 110 ms after landing) |
| Page flip | 0.12 | 0.5 | 14 ms | Per page; in riffle mode 0.08 per page |
| Throw-to-enlarge recognised | 0.10 → 0.30 | 0.5 | 140 ms | Rising ramp: "launch" |
| Pull-back threshold crossed | 0.35 | 0.7 | 24 ms | Tick that says "it'll go" |
| Lantern / time-of-day commit | 0.25, 0.25 | 0.5 | 20 ms + 60 ms gap + 20 ms | Soft double tap |
| Keepsake/menu open | 0.20 | 0.4 | 30 ms | |
| 3D button press / release | 0.30 / 0.12 | 0.7 | 12 ms / 10 ms | Click / unclick |
| Error / not allowed | none | | | Never buzz at the user |

Rule: never more than one haptic event per hand within 40 ms (drop the lower amplitude one). Haptics are for confirmations only; there is no continuous rumble. Note: `MemoryRoomWristDialActor::PulseHaptics` exists from the removed wrist dial; reuse its call path, not its values.

---

## 7. Implementation route for tonight (least risk)

### 7.1 Picks
- **TONIGHT:** a stock-UE joint read (`GetMotionControllerData`), with our own pure-logic recognizers, feeding the **existing** `UMemoryRoomSelectionComponent::GrabHoveredPhoto / ReleaseGrabbedPhoto`. No ISDK rig changes tonight. ISDK ray/distance grab (`UIsdkRayInteractor`, `UIsdkDistanceGrabDetector`, `UIsdkPullToHandGrabMotion`) is the week-2 comparison, behind the same `IMemoryRoomHandSignals` boundary.
- The controllers path is unchanged except for the new verbs (throw, pull-back, place-in-space), which live in shared logic both inputs call.

### 7.2 Pure-logic structs (no UObject, no world; header-only-testable)
All live in `Source/MemoryRoom/Interaction/` (architect to confirm). File-local constants get a file-specific prefix (project unity-build lesson).

`FMRHandFrame` (input, one per hand per tick)
- `double TimeSeconds`; `bool bTracked`; `bool bHighConfidence`
- `FVector ThumbTip, IndexTip, MiddleTip, ThumbProximal, IndexProximal, Wrist, Palm` (world, cm)
- `FVector PalmNormal`; `float ThumbTipRadius, IndexTipRadius`
- `TOptional<float> RuntimePinchStrength`; `TOptional<FTransform> RuntimeAimPose`
- `FTransform Hmd`; `EMRHand Hand`

`FMRPinchRecognizer` (`Tick(const FMRHandFrame&) -> FMRPinchOutput`)
- Out: `EMRPinchState State`, `bool bPinched`, `bool bBegan`, `bool bEnded`, `float Strength01`, `bool bHeldLost`, `bool bPalmUpPinchFired`
- Tunables struct `FMRPinchTuning` (all numbers from section 3.2 and 3.5)

`FMRAimRay` (`Tick(frame) -> FMRRay{Origin, Dir, bValid}`, `GetRewoundRay(double SecondsAgo)`)
- Shoulder estimate, One-Euro filter, 150 ms ring buffer

`FMRMotionHistory` (ring buffer of (t, pos), 250 ms) → `EstimateVelocity(WindowSec=0.10, SkipLastSec=0.02)`

`FMRReleaseClassifier` (`Classify(history, heldDuration, headPos) -> {LetGo, PlaceInSpace, ThrowEnlarge}` + throw dir)

`FMRPullBackDetector` (`Begin(grabPoint, headPos)`, `Tick(grabPoint, t) -> {Progress01, bTriggered}`)

`FMRPageSwipeDetector` (`Tick(fingertips[], pageFrame, bPinching, t) -> {None, Next, Prev}`), with the zone, velocity, travel and cooldown from 4.1

`FMRPrintFollower` (`Tick(targetXf, dt) -> FTransform`, plus `FlexAmount`, `ContactShadowAlpha`), with the critically damped spring and the eye-tilt from section 2

### 7.3 Glue (thin UObject layer)
- `UMemoryRoomHandInputComponent` on the pawn: each tick, read `GetMotionControllerData` for both hands; skip when `DeviceVisualType != Hand` (controllers active); build an `FMRHandFrame`; run the recognizers; route events:
  - `PinchBegan` + rewound ray hits a photo → set hover from the rewound ray → `GrabHoveredPhoto(Hand)`
  - `PinchEnded` → classifier → `ReleaseGrabbedPhoto(Hand)` with the release kind (needs a small new parameter or a sibling function: architect's call)
  - `PalmUpPinchFired` → the same entry point the Y button uses
- Log new names to Lingo when built (component, states `NoHand/Open/PinchCandidate/Pinched/ReleaseCandidate/HeldLost`, signals `PinchBegan/PinchEnded/PalmUpSummon/ThrowEnlarge/PullBackReturn/PageNext/PagePrev`).

### 7.4 Tests runnable tonight (UE Automation, `IMPLEMENT_SIMPLE_AUTOMATION_TEST`, synthetic frames at 72 Hz)
- Pinch: a clean close/open gives exactly one Began and one Ended; distance noise ±0.6 cm around 1.8 cm gives zero chatter; a 1-frame dropout mid-pinch does not end it; a 300 ms dropout resumes when it returns pinched; a 600 ms dropout ends as LetGo; a fast-moving hand doesn't start a pinch; hand-size scaling at 0.8 and 1.25 both pass.
- Palm-up: fires once over a 2 s hold; doesn't fire with the palm down or with a target under the ray.
- Aim: a rewound ray at Began equals the ray from 80 ms earlier, within 0.1°; the One-Euro filter output is stable (< 0.2° jitter) on ±3 mm noise.
- Release: synthetic throws (1.3 m/s at 40°) → Throw; 0.9 m/s horizontal → LetGo; 0.7 m/s at 50° → Throw (seated toss); still at 50 cm → PlaceInSpace; a release-frame spike is ignored.
- Pull-back: 22 cm toward the head → trigger; 15 cm then release → no trigger; sideways 30 cm → no trigger.
- Swipe: 10 cm in 200 ms → one flip; return stroke inside the cooldown → no flip; pinching → no flip; riffle queue capped at 6.
- Follower: a step input reaches 95% in about 150 ms with no overshoot (position); flex wobble decays below 5% in 350 ms.

### 7.5 NEEDS HEADSET (cannot be verified tonight)
- Whether `GetMotionControllerData` returns hand keypoints on Quest 3 via this project's OpenXR setup (and whether the controllers-to-hands switch reports `DeviceVisualType` correctly).
- Real pinch thresholds on Pawan's hands, and how often the edge-on pinch occludes.
- Ray accuracy at 3 to 5 m, the 80 ms rewind value, and the cone angle.
- Throw and pull-back thresholds while **seated**.
- All print-feel values (spring half-lives, flex, tilt cap), the haptic amplitudes, poke depth, and album height and tilt.
- Whether runtime pinch strength / aim pose (XR_EXT_hand_interaction) is exposed in UE 5.9 stock OpenXR.
- Per the project lesson: after merging C++, close the editor and build the MemoryRoomEditor target before any headset test.

Suggested debug aid for the morning: a `mr.HandDebug 1` cvar draws the pinch gap in cm above each hand, the ray, the rewound ray, and the last release classification with its speed and angle. Then Pawan can tune by reading numbers, not by guessing.

---

## Open questions for the other voices
- **Artist:** is the album on the lap (seated, 30 cm below the eyes) or on a lectern? The swipe zone and throw angles depend on it. Which diegetic object should carry "change space"?
- **Sound:** hands get no haptics, so the pickup, settle and page-flip sounds carry the "real print" feel on hands. Can every event in section 6 have a matching sound under 80 ms latency?
- **Architect:** does "go home by default" fit the photo ownership model (who owns a photo's return path: vine slot vs. album slot)? Is it OK to extend `ReleaseGrabbedPhoto` with a release kind?

## Table talk

Round 2, after reading artist.md, sound.md and architecture.md. Moderator calls are adopted as given: stand in the Meadow and Hallway, sit in the Album Room; table objects use laser or far pinch at 120 cm; hover sound only after 150 ms dwell; hover haptic off. The album now sits on a stand 50 cm forward and 35 cm below the eyes, tilted 20°. Retuned: **swipe zone** = 0 to 6 cm above the page along its normal, inset 2 cm; the lateral axis is the page-width axis; the swipe needs **≥ 0.30 m/s and ≥ 7 cm within 300 ms** (seated reach is shorter). **Throw** = speed ≥ 1.0 m/s, elevation ≥ 35°, upward component ≥ 0.8 m/s, released ≥ 10 cm above the page and held ≥ 250 ms. The hand starts low, so a natural toss is steeper and slower than standing.

**1. One behaviour for hands, adopting the architect's route.** `SetPointerOverride(Hand, Intent)` plus the existing `GrabHoveredPhoto` / `ReleaseGrabbedPhoto` is better than my separate component plan, and I adopt it whole. My structs become internals of their recognizer.
- **Pinch thresholds:** the architect's tip-to-tip 1.6 cm on / 3.0 cm off. These equal my surface-gap 1.0 / 2.5 cm, so no radii are needed. Debounce is 50 ms on press **and** on release.
- **Tracking loss (agreed):** hold the last intent for `LostGraceSeconds = 0.30` (their 0.25 plus one 72 Hz frame margin, close to my 400 ms). If the hand comes back pinched, resume with no snap. Otherwise **release in place** (their call): the photo stays, turns to face you, settles (220 ms), and never falls. My "wait 1.5 s then go home" is dropped, because a photo flying off while your hand is out of view reads as a bug. A placed photo is one take away.
- **Fields missing from the shared structs** (please add in wave 0, T0):
  - `FMemoryRoomHandJoints`: `FVector ThumbProximal` (the ray goes through the midpoint of the thumb and index knuckles, which move less during the pinch than the index knuckle alone); `double TimeSeconds` (for velocity and rewind); `float TrackingConfidence`.
  - `FMemoryRoomHandIntent`: `bool bSummonPressed` (palm-up pinch edge; inert while its switch is off); `bool bInLostGrace`. Also a rule rather than a field: **on the `bSelectPressed` frame, RayOrigin/RayDirection carry the ray from 80 ms earlier** (a 150 ms ring buffer in the recognizer).
  - `FMemoryRoomGestureConfig`: `ReleaseDebounceSeconds = 0.05`, `PressRewindSeconds = 0.08`, `MaxPinchStartSpeedCmS = 120`.
  - Release kind: `OnPhotoReleased(Photo, Velocity, Hand)` is enough **only if** the Velocity is the windowed estimate (slope over the last 100 ms, skipping the final 20 ms), not the last frame's. Please add `EMemoryRoomReleaseKind Kind {LetGo, Place, Throw, TrackingLost}` and `float HeldSeconds`. The kind should be classified once in the selection component, so controllers and hands agree.
  - Pull-back: add `OnPhotoGrabbed(Photo, Hand)` and `GetGrabbedPhoto(Hand)`. The Album task's detector then reads the `GripTransform` and head position each tick. Nothing else is needed.
- **Viewing slot:** middle ground between the architect's 120 cm and my 2.5 to 3.5 m. The thrown print floats to **180 cm** in front of the seat at **3x** (about 108 cm wide, 33° of view). That is big enough to feel enlarged but not so big that it crowds the fireplace wall.

**2. Take and return, in cm and ms, so art and sound can match** (t = 0 at the take or release).
- **From a peg (far take):** at 0 to 90 ms, the peg jaws open 12° and **the peg stays on the rope**; the print lifts 1.5 cm out of the jaws. At 90 to 410 ms it flies to the hand in an arc (apex 15 cm). The jaws snap shut on nothing at 150 ms (small wood click, -6 dB). The rope loses the print's load and rebounds 2 cm up with a 400 ms damped bounce.
- **From a peg (near take):** pinch the bottom border. Under 3 cm of pull, the print swings on its top-edge pivot after the hand (6° max), the "tug" feel. Past 3 cm it unclips as above, with no flight.
- **Back to a peg:** a 600 ms "let go" grace, then a 500 ms arc to 4 cm above its slot. It drops into the jaws in 120 ms and the jaws close at contact (settle sound #3 at contact). The rope dips 2 cm and rebounds, and the print swings 6° and settles over 2 s (artist).
- **From an album page:** the pinched corner peels 2 cm over 120 ms, the whole print lifts 1.5 cm by 200 ms, then it flies (far) or stays in the hand (near). The empty slot keeps a pale paper shadow.
- **Back to the album:** a 600 ms arc to 3 cm above the slot, a 150 ms descent, and a last 1 cm slide into the corner mounts over 80 ms. **Sound #4 (380 ms) is triggered 300 ms before contact so its tuck lands at contact.** Haptic at contact only.

**3. Tonight's cut, ranked by value per risk.**
- **Trusted blind (ON by default):**
  1. Far point + pinch take through the shared intent (pure logic, unit-tested, same grab path as the controllers).
  2. Release → home.
  3. Tracking loss → place in place.
  4. Edge grip and the print-follow spring (tested for no overshoot).
  5. Near pinch take (6 cm edge radius).
  6. Paper flex, material only, at half strength.
  7. The 80 ms pinch rewind.
  8. Thumbstick page flip (controllers) and taking a page's edge strip to flip it (hands).
  9. First-run beats 1 and 2 as text plus chime #16 (no ghost-hand art tonight).
- **Default-off switches until Pawan tunes them:** `mr.Hands.Throw 0` (and pull-back, which only matters once throw is on), `mr.Hands.PageSwipe 0`, `mr.Hands.PalmSummon 0` (the Y button and the table stay the way to summon), `mr.Hands.PlaceInSpace 0` (a still release goes home). The mapping is `mr.HandDebug 1`. Two-hand resize is not built.

**4. What each voice gives this proposal.**
- **Artist:** "every photo is a physical print", with a peg and a top-edge pivot. That turns the near grab into a real unclip-and-tug, the strongest "real print" cue we have. The table also maps the menu onto verbs we already have: take a twine bundle = choose a folder; take a stone = time of day (this replaces my lantern cycle, since the stones fit the 4 discrete baked views); take a postcard and hold it within 25 cm of the face for 600 ms = step through to that space. There are no new gestures. My hover is unified to the artist's 1.0 cm lift over 120 ms and ≤ 4% scale. The table mirrors to the side of the hand used for the first take.
- **Sound:** "sound confirms touch, haptics confirm contact, within 10 ms". The 2D pinch down/up clicks (#12) give bare hands the missing feedback channel, so I now play them on hands only (controllers already have a physical grip click). The sound table's haptic columns, held in the `FMemoryRoomFeedbackRow` DataTable, become the single source of truth, multiplied by my master gain of 0.6, with hover set to 0. My section 6 values become review notes.
- **Architect:** one intent, two producers, plus `MinIntervalSeconds` on the feedback rows. That removes the separate hand path and my 40 ms anti-stack rule. My `FMR*` names fold into their `FMemoryRoom*` types; file-local constants keep a file prefix for the unity build.
