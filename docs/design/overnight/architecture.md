# Overnight architecture: six features, built in parallel

Author: architect voice. Status: v2, after table talk round 2 (see the last section). Branch base: `feature/time-of-day-menu`.
Each feature still ships as its own branch + PR (git rule); this doc fixes the seams between them.

## 0. The one idea

**Wave 0 writes the shared headers; later waves write `.cpp` bodies and their own new files.**
Two short Foundations tasks add the shared types, the two cross-task subsystems' headers (feedback, load flow)
and every declaration that existing headers need. After that no builder touches a header someone else
uses, merges are text-disjoint, and a morning fix is usually Live Coding (Ctrl+Alt+F11), not a full rebuild.

Rules for every builder: one owner per file per wave; ≤6 files; file-local constants and CVar statics carry
a file prefix (`CVarMRLoadFlow_Enabled`); build with unity ON; log every new named thing to Lingo.
Every feature has a **CVar kill switch** (`DefaultEngine.ini [ConsoleVariables]` or the console), no rebuild.

## 1. Module map

| Folder | New file(s) | Responsibility |
|---|---|---|
| `Shared/` | `MemoryRoomOvernightTypes.h` | All shared enums/structs (1.1). Header-only. |
| `Flow/` | `MemoryRoomLoadFlowMachine.h/.cpp`, `MemoryRoomLoadFlowSubsystem.h/.cpp` | A: pure state machine + world subsystem, timing log. |
| `Flow/` | `MemoryRoomFirstRunActor.h/.cpp` | F: three first-run beats, completion-gated, saved flag. |
| `Interaction/` | `MemoryRoomHandSignals.h/.cpp` | B (pure): `FMRHandFrame`, `FMRPinchRecognizer`, `FMRAimRay`, `FMRMotionHistory` (interaction.md 7.2). |
| `Interaction/` | `MemoryRoomReleaseLogic.h/.cpp` | B (pure): `FMRReleaseClassifier`, `FMRPullBackDetector`, `FMRPageSwipeDetector`. |
| `Interaction/` | `MemoryRoomHandInputComponent.h/.cpp` | B glue: reads OpenXR joints, feeds the selection component. |
| `Print/` | `MemoryRoomPrintMotion.h/.cpp` | Pure: `FMRPrintFollower` (held lag/tilt), settle, flip curve, hang sway. |
| `Feedback/` | `MemoryRoomFeedbackSubsystem.h/.cpp` | F: one bus, event -> sound variants + haptic. |
| `Core/` | `MemoryRoomClotheslineLayout.h/.cpp` | Meadow clothesline as `IMemoryRoomLayout` (pure). |
| `Space/` | `MemoryRoomClotheslineActor.h/.cpp` | Posts, sagging rope splines, pegs drawn from the layout's spans. |
| `Space/` | `MemoryRoomTravelSubsystem.h/.cpp` | GameInstance subsystem: carries "arrive dark" + target space across OpenLevel. |
| `Album/` | `MemoryRoomAlbumLayout.h/.cpp` | Book spreads + 8 collage templates as `IMemoryRoomLayout` (pure). |
| `Album/` | `MemoryRoomAlbumBookActor.h/.cpp`, `MemoryRoomAlbumRoomAnchor.h/.cpp` | Book on its stand (flip, page frame); placed anchor in AlbumRoom.umap. |
| `Menu/` | `MemoryRoomMenuTableActor.h/.cpp` | Diegetic table: bundles = folders, stones = time of day, postcards = spaces. |
| `Tests/` | `MemoryRoomOvernight<Task>Tests.cpp` | One test file per task (no shared test file). |

### 1.1 Shared types (`Shared/MemoryRoomOvernightTypes.h`) — builders must not redefine

```cpp
UENUM(BlueprintType) enum class EMemoryRoomPointerSource : uint8 { None, Controller, Hand };

USTRUCT(BlueprintType) struct FMemoryRoomHandIntent {          // what both controllers and hands produce
    EMemoryRoomPointerSource Source = None; bool bTracked = false;
    FVector RayOrigin; FVector RayDirection = FVector::ForwardVector;   // world, unit dir
    FTransform GripTransform; float PinchStrength = 0.f;
    bool bSelectDown = false, bSelectPressed = false, bSelectReleased = false;  // post-debounce edges
    float Confidence = 0.f; };

// How a grab ended. Controllers get the same verbs: their release is classified from motion history too.
UENUM(BlueprintType) enum class EMemoryRoomReleaseKind : uint8 { Auto, LetGo, PlaceInSpace, ThrowEnlarge, PullBack, Cancel };

// Where a print belongs. Set by the manager's layout pass only; read by everyone else.
USTRUCT(BlueprintType) struct FMemoryRoomPhotoHome {
    EMemoryRoomSpace Space = EMemoryRoomSpace::Meadow;
    int32 PhotoIndex = INDEX_NONE;          // index in the manager's photo list = slot in the active layout
    FTransform HomeWorld;                   // refreshed every layout pass while the print is Home/Returning
    int32 AlbumSpread = INDEX_NONE; };      // album only: the spread holding the slot (pull-back flips to it)

// A print's own state. Owned by AMemoryPhotoActor; the layout pass only moves prints in Home.
UENUM(BlueprintType) enum class EMemoryRoomPrintState : uint8 { Home, Held, Returning, Placed, Enlarged };
UENUM(BlueprintType) enum class EMemoryRoomPrintFace : uint8 { Front, Back, Flipping };

UENUM(BlueprintType) enum class EMemoryRoomLoadPhase : uint8 { Idle, Covering, Clearing, Loading, Revealing };
UENUM(BlueprintType) enum class EMemoryRoomLoadReason : uint8 { Album, Folder, Space, Startup };
UENUM(BlueprintType) enum class EMemoryRoomLoadMode : uint8 { PrintReveal, DarkCover };

// Append only, never reorder. Row names in the feedback table = these names.
UENUM(BlueprintType) enum class EMemoryRoomFeedback : uint8 {
    None,
    PhotoHover /*after 150 ms dwell*/, PhotoGrab, PhotoLetGo, PhotoSettle, PhotoReturn /*arrives home*/,
    PhotoThrowEnlarge, PhotoPullBack, PrintFlip /*one print turns face-up; throttled*/,
    PinchDown, PinchUp, ScrollWhoosh,
    MenuHover, MenuPress, MenuTouch,
    PageFlip, AlbumOpen, AlbumClose,
    FolderLoaded /*once per folder, at reveal*/, LoadCover, LoadReveal, SpaceEnter,
    HintAppear, Error, Count UMETA(Hidden) };

// Payload for every event: world position and hand always present.
USTRUCT(BlueprintType) struct FMemoryRoomFeedbackContext {
    FVector Location = FVector::ZeroVector; bool bSpatial = true;   // false => 2D
    EControllerHand Hand = EControllerHand::AnyHand;               // AnyHand => no haptic
    EMemoryRoomPointerSource Source = None;                         // Hand source => no haptic, sound only
    int32 Variant = INDEX_NONE;                                     // e.g. PageFlip 0 slow/1 quick/2 double; -1 = random
    float Intensity = 1.f; };                                       // scales volume and haptic amplitude

USTRUCT(BlueprintType) struct FMemoryRoomFeedbackRow : public FTableRowBase {
    TArray<TSoftObjectPtr<USoundBase>> Sounds;      // variants (sound.md section 4 names)
    TSoftObjectPtr<USoundAttenuation> Attenuation; TSoftObjectPtr<USoundConcurrency> Concurrency;
    float VolumeMultiplier = 1.f, PitchJitter = 0.03f, MinIntervalSeconds = 0.06f; bool bSpatial = true;
    TSoftObjectPtr<UHapticFeedbackEffect_Base> HapticEffect;        // preferred (sound.md: curve assets)
    float HapticAmplitude = 0.f, HapticFrequency = 0.5f, HapticSeconds = 0.f; };  // used if no effect asset
```

### 1.2 Public APIs (headers written in wave 0 or by the task that owns the new file)

```cpp
// Flow/MemoryRoomLoadFlowSubsystem.h  (T0a; body T1)
UCLASS() class UMemoryRoomLoadFlowSubsystem : public UTickableWorldSubsystem {
    static UMemoryRoomLoadFlowSubsystem* Get(const UObject*);
    // false => flow off (CVar): caller does the old direct reload. OnSwap runs once: in DarkCover at full
    // dark, in PrintReveal after the old prints have turned face-down. It must clear + start the load.
    bool BeginReload(EMemoryRoomLoadReason Reason, EMemoryRoomLoadMode Mode, TFunction<void()> OnSwap);
    void NotifyPhotoReady(int32 Ready, int32 Total);  void NotifyLoadFinished(int32 Total);
    EMemoryRoomLoadPhase GetPhase() const;  EMemoryRoomLoadMode GetMode() const;
    bool ShouldSpawnFaceDown() const;      // manager asks when spawning a print
    FMemoryRoomLoadFlowConfig Config; };   // Cover 0.30 s, MinDark 0.10, MinReady 8, LoadTimeout 4, Reveal 0.45, Watchdog 7

// Feedback/MemoryRoomFeedbackSubsystem.h  (T0a; body T4)
UCLASS() class UMemoryRoomFeedbackSubsystem : public UWorldSubsystem {
    static UMemoryRoomFeedbackSubsystem* Get(const UObject*);
    void Play(EMemoryRoomFeedback Event, const FMemoryRoomFeedbackContext& Ctx);
    UFUNCTION(BlueprintCallable) void PlayAt(EMemoryRoomFeedback Event, FVector Location, EControllerHand Hand);
    void SetTable(UDataTable* Table);  void SetThemeFallback(const UMemoryRoomThemeAsset* Theme); };

// Space/MemoryRoomSpaceSubsystem.h  (T0b header + stubs; body T8)
// enum EMemoryRoomSpace gains AlbumRoom (appended).
struct FMemoryRoomSpaceInfo { EMemoryRoomSpace Space; FName MapPackage; /* None = lives in the Meadow map */
                              bool bSeated; bool bAllowLocomotion; FText DisplayName; };
static const FMemoryRoomSpaceInfo& GetSpaceInfo(EMemoryRoomSpace Space);
void HoldDark(FName Owner, float OutSeconds, TFunction<void()> OnDark);  void ReleaseDark(FName Owner, float InSeconds);
float MaxHoldDarkSeconds = 8.f;          // auto-release + warning
bool IsSpaceAvailable(EMemoryRoomSpace Space) const;  // CVar + map present in the package list

// MemoryRoomSelectionComponent.h  (T0b; body T2b)
void SetPointerOverride(EMemoryRoomHand Hand, const FMemoryRoomHandIntent& Intent);
void ClearPointerOverride(EMemoryRoomHand Hand);  bool HasPointerOverride(EMemoryRoomHand Hand) const;
void ReleaseGrabbedPhotoAs(EMemoryRoomHand Hand, EMemoryRoomReleaseKind Kind, FVector VelocityCmS);
// ReleaseGrabbedPhoto(Hand) stays (Blueprint pawn) and means ReleaseGrabbedPhotoAs(Hand, Auto, history velocity).
DECLARE_MULTICAST_DELEGATE_ThreeParams(FMemoryRoomPhotoReleased, AMemoryPhotoActor*, EMemoryRoomReleaseKind, EMemoryRoomHand);
FMemoryRoomPhotoReleased OnPhotoReleased;
float HoverDwellSeconds = 0.15f;         // moderator call: hover sound after 150 ms dwell

// MemoryPhotoActor.h  (T0b; body T7) — the print owns its own look and motion
void SetPrintFace(EMemoryRoomPrintFace Face, bool bAnimate);  // flip 0.35 s about the vertical axis
bool IsFaceDown() const;      // when a texture arrives while face-down, the actor flips itself and fires PrintFlip
void SetHome(const FMemoryRoomPhotoHome& Home);  const FMemoryRoomPhotoHome& GetHome() const;
EMemoryRoomPrintState GetPrintState() const;
void BeginHeld(EMemoryRoomHand Hand);  void SetHeldTarget(const FTransform& GripWorld, float Dt); // FMRPrintFollower
void EndHeld(EMemoryRoomReleaseKind Kind, FVector VelocityCmS); // LetGo: 600 ms grace then Returning (700 ms)
void SetHangPivot(bool bHanging, float SwayScale);             // clothesline: pivot on top edge, never > 8 deg

// AMemoryRoomManager.h  (T0b; bodies T9 in AMemoryRoomManager.cpp, T10 in Space/MemoryRoomManagerSpaces.cpp)
void BeginCoveredReload(EMemoryRoomLoadReason Reason);         // T9
IMemoryRoomLayout* GetInterfaceLayout();                       // T10: hallway, clothesline or album; null = spiral
UPROPERTY(Transient) TObjectPtr<class UMemoryRoomHandInputComponent> HandInput;  // forward-declared class
```

## 2. Load flow (A): one machine, two looks

```
 Idle -Begin-> Covering -> Clearing -NotifyCleared-> Loading -ready>=min(MinReady,Total) | Finished | LoadTimeout-> Revealing -> Idle
 WATCHDOG: any phase, flow total > 7 s => Revealing (bTimedOut). Begin while busy: reuse the current cover, swap again.
```

| Phase | PrintReveal (default; artist) | DarkCover (fallback) |
|---|---|---|
| Covering | Every visible print turns face-down (`SetPrintFace(Back)`), 0.30 s. No darkness. | `HoldDark` 0.30 s. |
| Clearing | OnSwap: manager clears + restarts load; new prints spawn **visible, face-down**, in their slots. | OnSwap at full dark; prints spawn hidden as today. |
| Loading | Each print flips itself face-up as its texture lands (`PrintFlip`, throttled to 1 per 60 ms). Machine waits for MinReady. | Wait for MinReady (8) or 4 s. |
| Revealing | Fire `FolderLoaded` once. Prints still face-down keep flipping as textures land; nothing is hidden. | `ReleaseDark` 0.45 s, `FolderLoaded`. |

Mode choice: PrintReveal when the reason is Album/Folder and the space stays the same; DarkCover for Space/Startup,
for 0 photos, and when `mr.LoadFlow.Mode 1`. Spawn face-down is a manager question to the flow (`ShouldSpawnFaceDown`)
at the spawn site (:3172), so the unhide at :3297 still works for both looks.

Manager hooks (T9, all in `AMemoryRoomManager.cpp`): `ScheduleAlbumReload` :2411 timer callback -> `BeginCoveredReload(Album)`;
`BeginCoveredReload` = `if (!Flow->BeginReload(R, Mode, [this]{ ReloadPhotoLibrary(); })) ReloadPhotoLibrary();`;
`ProcessGalleryLoadBatch` :3138 -> `NotifyPhotoReady`; `FinishGalleryLoad` :3213 -> `NotifyLoadFinished`; spawn :3172 face-down.
`MemoryRoomMenuActor.cpp:1185` (folder path) -> `BeginCoveredReload(Folder)` (T3).

**Never stuck:** machine watchdog 7 s; `MaxHoldDarkSeconds` 8 s; EndPlay and space switches `ReleaseDark` all owners; 0 photos finishes at once.
A face-down print whose texture fails shows its back with the pencilled date (honest, not broken) and logs once.

Log (`LogMemoryRoomFlow`, one line per phase, then a summary):
```
[LoadFlow] #12 reason=Folder mode=PrintReveal phase=Covering  ms=301 ready=0/0
[LoadFlow] #12 reason=Folder mode=PrintReveal phase=Loading   ms=842 ready=8/143 timeout=0
[LoadFlow] #12 total_ms=1613 hidden_ms=0 first_face_ms=410 timedout=0
```
Kill switches: `mr.LoadFlow.Enabled` (1), `mr.LoadFlow.Mode` (0 PrintReveal, 1 DarkCover), `mr.LoadFlow.MinReady` (8).

## 3. Input (B)

- **One intent, two producers.** Controllers stay as today (Blueprint pawn). Hands: `UMemoryRoomHandInputComponent` builds
  `FMRHandFrame` from `UHeadMountedDisplayFunctionLibrary::GetMotionControllerData` (only when `DeviceVisualType == Hand`),
  runs the interaction designer's recognizers, pushes `SetPointerOverride`, and calls the **same** `GrabHoveredPhoto(Hand)` on
  `PinchBegan` (using the **rewound ray**, 100 ms back, so the pinch motion does not drag the aim off the photo) and
  `ReleaseGrabbedPhotoAs(Hand, Classifier result)` on `PinchEnded`.
- Selection component change is small: override replaces `Start` :261 and `AimDirection` :262 and skips the `!Pointer`
  early-out :244 while set; hover sound/haptic waits `HoverDwellSeconds`; held update calls `Photo->SetHeldTarget`.
- **Release kinds:** `Auto` classifies with `FMRReleaseClassifier` from the selection component's own `FMRMotionHistory`
  (so controllers throw too). Pull-back is detected while an Enlarged print is held (`FMRPullBackDetector`).
- **Tracking loss** (interaction 3.4): hold for 400 ms; hand returns pinched => resume; else LetGo => hover 1.5 s, then home.
- **Switching:** per hand, per frame; hands only when the runtime reports a hand. On a switch mid-grab: LetGo first.
- Haptics only for Controller source (the bus checks `Ctx.Source`); hands rely on sound.
- Kill switches: `mr.Hands.Enabled` (1), `mr.Hands.Throw` (1), `mr.Print.Motion` (1; 0 = old snap), `mr.HandDebug` (0).

## 4. Spaces (D, E) and layouts

**Album Room route: accepted as a separate baked map** (`/Game/Maps/AlbumRoom`), switched by fade + OpenLevel.
Meadow and Hallway stay together in the Meadow map (hallway 500 m below, as today).

What the space subsystem needs (T8):
1. `GetSpaceInfo` table: Meadow {MapPackage=None, standing}, Hallway {None, standing, no locomotion}, AlbumRoom {AlbumRoom map, seated}.
2. `RequestSpace(S)`: fade out; at dark, if S's map != current map: save S, set `UMemoryRoomTravelSubsystem::PendingArrival = {S, bArriveDark=true}`,
   `UGameplayStatics::OpenLevel`. Same map: broadcast `OnSpaceChanged` as today.
3. Startup: the subsystem starts **dark** when `PendingArrival.bArriveDark` (fade amount 1 at Initialize), applies the saved space;
   if the saved space lives in another map than the one that opened, it travels at once while still dark.
   The release comes from the load flow's first reveal (reason Startup, DarkCover), so no one sees photos pop in.
4. The manager learns its space from the map, not from the save: at BeginPlay it looks for a placed `AMemoryRoomAlbumRoomAnchor`
   (seat transform, book). Found => ActiveSpace = AlbumRoom, layout = album. Not found => Meadow/Hallway from the save.

What breaks, and the guard:
| Breaks | Guard |
|---|---|
| OpenLevel destroys the manager, photo list and texture cache: every texture reloads (1-3 s) | Arrive dark + load flow DarkCover; album only requests spread ±1 (≤24 textures) |
| Quest shows a frozen or black frame during the level load | Enable the OpenXR/Meta loading splash for the travel; the fade card is already dark on both sides |
| The new map lacks game mode / manager, or a copied level blueprint spawns a 2nd manager | Map built from empty, World Settings `BP_MemoryRoomGameMode`, one placed `BPMemoryRoomManager`, no level-blueprint copy; a PIE count of managers is in the map's done-check |
| Enclosing meshes (room shell, backdrop) eat pointer traces | Collision off on shell and backdrop; done-check: a trace from the seat to the album hits a photo |
| Time-of-day director, vine, sky are Meadow-only | They already tolerate absence? T10 verifies; manager skips Meadow-only setup when the anchor is found |
| A saved AlbumRoom when the map is missing from the cook list | `IsSpaceAvailable` checks the package exists; fallback Meadow + warning |

Why I accept it (I proposed in-world in v1): a bake is most of the cozy look, unloading Megascans helps Quest memory, and it lets an
editor agent build the room in parallel with zero C++ conflicts. What would send us back to in-world: if travel on device takes > 4 s
or the splash cannot hide it, or if the album must share a held print with the meadow.

**Layouts.** The manager's spiral is inline maths (`LayoutSpawnedPhotos` :4306-4451); only the hallway goes through `IMemoryRoomLayout`.
T9 generalises that one branch: `IMemoryRoomLayout* L = GetInterfaceLayout()` replaces the hallway-only path, so hallway,
clothesline and album share it and the spiral stays as the untouched fallback. The layout pass sets each print's `FMemoryRoomPhotoHome`
and moves only prints in `Home`; a `Returning` print flies to `Home.HomeWorld` itself. **The manager owns where home is; the print
owns how it gets there.**
- Clothesline: `FMemoryRoomClotheslineLayout` (3 spans, 4 posts, radius 300 cm, 150°, sag 18 cm + 2 cm per print up to 28, a second
  rope at 105 cm for more photos; "scroll" moves prints along the ropes). It also exposes `GetSpans()` (post positions, sag curve) for the
  actor. Selected by `mr.Meadow.Layout` (0 vine spiral, 1 clothesline; default 1 once Pawan has seen it, 0 tonight). The vine stays.
- Album: `FMemoryRoomAlbumLayout` (spreads of up to 8 templates, ±1 cm seeded jitter), local space at the book's page frame
  (stand tilted 20°, 50 cm forward, 35 cm below the eyes). Visible range = current spread ±1.

## 5. Feedback bus (F)

- `Play(Event, Ctx)`: row from the theme's `FeedbackTable` (new field on `UMemoryRoomThemeAsset`, T0b) or a code table; per (event, hand)
  debounce; random variant; 3D with the row's attenuation or 2D; haptic: effect asset via `PlayHapticEffect`, else `SetHapticsByValue` + timer;
  one haptic per hand per 40 ms (drop the weaker). `HapticGain` CVar 0.6.
- Migration: `PlayThemeCue` stays as the fallback player. Call sites become `if (bus on) Play(...) else PlayThemeCue(...)`:
  `NotifyPhotoHovered` :1749 -> PhotoHover, `NotifyPhotoGrabbed` :1754 -> PhotoGrab, scroll :846 -> ScrollWhoosh (T9);
  hallway step `MemoryRoomManagerSpaces.cpp:281` (T10). With no table, rows fall back to the theme's single slots: the app sounds as today.
  Haptic-only calls from the selection component pass `Ctx.Location = ZeroVector` (sound skipped) so nothing double-chimes.
- First run: three beats from interaction.md (point, pinch/grip, let go), each waits for its action; slot `MemoryRoomFirstRun`.
- Kill switches: `mr.Feedback.Enabled` (1), `mr.Feedback.Haptics` (1), `mr.FirstRun.Enabled` (1).

## 6. Work split (v2)

| # | Task (one deliverable) | Owns (only these files) | Wave | Done-check |
|---|---|---|---|---|
| T0a | Shared types + cross-task headers with inert stubs | `Shared/MemoryRoomOvernightTypes.h`, `Feedback/MemoryRoomFeedbackSubsystem.h/.cpp`(stub), `Flow/MemoryRoomLoadFlowSubsystem.h/.cpp`(stub) | 0 | Editor target builds; behaviour unchanged |
| T0b | Declarations in existing headers + stub bodies | `AMemoryRoomManager.h`, `Space/MemoryRoomSpaceSubsystem.h/.cpp`(stubs), `MemoryRoomSelectionComponent.h`, `MemoryPhotoActor.h`, `MemoryRoomThemeAsset.h` | 0 (after T0a) | Editor target builds; PIE unchanged |
| T1 | Load-flow machine + subsystem body | `Flow/MemoryRoomLoadFlowMachine.h/.cpp`, `Flow/MemoryRoomLoadFlowSubsystem.cpp`, `Tests/...LoadFlowTests.cpp` | 1 | `MemoryRoom.Overnight.LoadFlow.{PrintRevealHappy,DarkCoverTimeout,ZeroPhotos,RestartWhileLoading,Watchdog}` |
| T2a | Pure hand + release logic | `Interaction/MemoryRoomHandSignals.h/.cpp`, `Interaction/MemoryRoomReleaseLogic.h/.cpp`, `Tests/...HandTests.cpp` | 1 | interaction.md section 8 cases as `MemoryRoom.Overnight.Hands.*` |
| T3 | Readable glass fallback + folder reroute | `MemoryRoomMenuActor.cpp`, `MemoryRoomUIGlass.h` (values only) | 1 | Fill 0.88 (0.92 bright), text ≥1.9 cm cap; menu lists 3 spaces; folder pick logs LoadFlow |
| T4 | Feedback bus + first run | `Feedback/MemoryRoomFeedbackSubsystem.cpp`, `Flow/MemoryRoomFirstRunActor.h/.cpp`, `Tests/...FeedbackTests.cpp` | 1 | `...Feedback.{Debounce,FallbackToTheme,HandSourceNoHaptic,HapticSpacing40ms}` |
| T5 | Album layout (pure) | `Album/MemoryRoomAlbumLayout.h/.cpp`, `Tests/...AlbumTests.cpp` | 1 | `...Album.{PacksAll,SpreadRangeOnly,TemplatesFit,Jitter1cm}` |
| T6 | Clothesline layout (pure) | `Core/MemoryRoomClotheslineLayout.h/.cpp`, `Tests/...ClotheslineTests.cpp` | 1 | `...Clothesline.{SagGrowsWithLoad,MaxSag28,NoOverlap,PegContact05cm}` |
| T7 | The print: border, thickness, back, flip, held follow, settle, return flight, hang sway | `MemoryPhotoActor.cpp`, `Print/MemoryRoomPrintMotion.h/.cpp`, `Tests/...PrintTests.cpp` | 1 | `...Print.{SettleOvershoot3pct,SwayMax8deg,FlipEndsFaceUp,FollowerNoOvershoot2cm}` |
| T8 | Space registry + map travel | `Space/MemoryRoomSpaceSubsystem.cpp`, `Space/MemoryRoomTravelSubsystem.h/.cpp`, `Tests/...SpaceTests.cpp` | 1 | `...Space.{HoldDarkWatchdog,SavedAlbumRoomFallsBackWhenMissing,ArriveDark}` |
| M1 | AlbumRoom.umap (editor agent, not C++): shell, chair, stand, fire, bake | `Content/Maps/AlbumRoom.umap` + its built data | 1 | Agent-notes checklist: game mode, 1 manager, no copied level BP, enclosing collision off, bake with preview off |
| T2b | Hand glue + selection changes | `Interaction/MemoryRoomHandInputComponent.h/.cpp`, `MemoryRoomSelectionComponent.cpp` | 2 (T2a, T7) | Controllers unchanged in PIE; `mr.HandDebug 1` draws gap + ray; dwell hover |
| T9 | Manager .cpp hooks | `AMemoryRoomManager.cpp` (load hooks, face-down spawn, interface-layout branch, feedback call sites, HandInput creation) | 2 (T1, T4) | PIE: folder pick = backs then flips, 5 LoadFlow lines; spiral unchanged with `mr.Meadow.Layout 0` |
| T10 | Spaces wiring + clothesline actor | `Space/MemoryRoomManagerSpaces.cpp`, `Space/MemoryRoomClotheslineActor.h/.cpp` | 2 (T6, T8) | PIE: clothesline shows with `mr.Meadow.Layout 1`; hallway round trip; one manager |
| T11 | Album book + anchor (+ throw/pull-back home rules) | `Album/MemoryRoomAlbumBookActor.h/.cpp`, `Album/MemoryRoomAlbumRoomAnchor.h/.cpp` | 2 (T5, T2a) | Swipe/stick flips a spread; enlarged print pulled back lands in its slot |
| T12 | Diegetic menu table | `Menu/MemoryRoomMenuTableActor.h/.cpp` | 2 (T3) | Bundles reload folders, stones switch time of day, postcards switch space; laser or far pinch |
| T13 | Place anchor + manager in AlbumRoom.umap, integrate, run all tests | `AlbumRoom.umap` only | 3 | All `MemoryRoom.Overnight.*` green; PIE Meadow -> AlbumRoom -> Meadow, no stuck dark |

Wave 1 runs 9 in parallel (8 builders + 1 editor agent) — over the >3 fan-out line, so the Conductor confirms the plan first.

## 7. Risks

| # | Risk | Cheap guard |
|---|---|---|
| 1 | **Stuck dark** after a map travel (the new world starts dark and nothing releases it) | Start-dark has its own 8 s watchdog in the subsystem; the load flow's Startup reveal releases it; `mr.Spaces.AlbumRoom 0` |
| 2 | Face-down prints that never flip (texture never arrives) look like a broken app | Backs are designed (date in pencil); revealing never waits on them; log counts them |
| 3 | Hands fight the Blueprint pawn (double grab, ray flicker) | Override only for runtime-reported hands; LetGo before switch; `mr.Hands.Enabled 0` |
| 4 | Merged build breaks though each worktree built alone | Headers frozen after wave 0; file prefixes; unity ON; T13 builds once |
| 5 | Generalised layout branch breaks the hallway | Spiral path untouched; hallway goes through the same interface it already uses; `mr.Meadow.Layout 0` |

Nobody can judge feel tonight: every PR that changes what Pawan sees, hears or does waits for his headset verdict.

## Table talk

**Artist, prints that turn over instead of a dark card.** The best idea at the table. The flow keeps one machine
with two looks, and the print owns its face: when a texture lands on a face-down print, the print flips itself. So the
manager needs no new per-photo hook, and the dark card is just the fallback mode. Your sizes for the clothesline,
border and backs go word for word into T6 and T7. Sway pivots on the top edge and never goes past 8°, as you asked.

**Moderator and artist, Album Room as its own map.** I've changed my mind and I accept it. The bake is most of the cozy
look, and the map can be built in parallel with no C++ conflicts. The cost is a reload on every visit, and we pay it behind a fade
that starts dark. It moves three things into code: a travel subsystem that survives OpenLevel, an anchor that tells
the manager "this map is the Album Room", and a startup that begins dark. Your lessons (game mode, one manager, no copied level
blueprint, collision off) are the map's done-check, not a note.

**Interaction designer, adopted your types.** `FMRHandFrame`, the pinch recognizer, the rewound ray, the release
classifier, pull-back and the swipe detector replace my recognizer. They come in by your names, in two pure files (T2a). My
`StepPrintMotion` gives way to your `FMRPrintFollower`, which now lives with the print (T7) because the print owns all of
its motion. `ReleaseGrabbedPhoto` gets a sibling, `ReleaseGrabbedPhotoAs(Hand, Kind, Velocity)`. The old call means `Auto`, so the
Blueprint pawn and controllers get throw, place and pull-back from the same classifier. "Go home by default" fits
cleanly: the manager owns where home is (`FMemoryRoomPhotoHome`, set every layout pass), and the print owns how it gets
there (`Returning`). Album pull-back gets the spread from `Home.AlbumSpread` and flips the book there.

**Sound designer, events and slots.** Every event you listed now exists: hover (after the 150 ms dwell), grab, settle, return,
throw, pull-back, page change (variant 0/1/2), folder loaded (once per folder, at reveal, with print flips as a separate
throttled event), and error. Every call carries a world position and the hand in `FMemoryRoomFeedbackContext`. Instead of growing
the theme asset by 15 slots, it gains one `FeedbackTable`. Each row holds a variants array, attenuation, concurrency and a
haptic curve asset, which matches your section 4. Hands get no haptics, as you and the interaction designer both said,
so the bus skips haptics for hand sources and your paper sounds carry the feel.

**Still open for Pawan:** clothesline or vine as the default Meadow layout (tonight the vine stays default; the clothesline is
one CVar away), and whether 1-3 s of travel into the Album Room feels calm or slow on the device.
