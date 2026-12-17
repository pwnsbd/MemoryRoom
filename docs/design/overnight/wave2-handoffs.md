# Wave-2 handoffs (what each finished task says the next one must do)

Collected by the Conductor from wave-0 and wave-1 reports. Read the section for the code you call.

## From T0b (frozen headers)

- Each owner keeps private state in a friend struct it defines in its own .cpp (`OvernightState`, `FMemoryRoomManagerOvernightFlow`, `FMemoryRoomManagerOvernightSpaces`, `PrintMotion` state); nobody adds members to a frozen header.
- Classes that did not exist yet are typed as their base class in headers (`HandInput` is `UActorComponent*`, `ClotheslineActor` is `AActor*`); cast in the .cpp.
- `AMemoryRoomManager::GetInterfaceLayout` has an inert stub at the end of `AMemoryRoomManager.cpp`. **T9 owns its body** (decision). T10 does not touch `AMemoryRoomManager.cpp`.
- T10 cannot include T11's anchor class; find anchors by actor tag (`AlbumRoomSeat`, `AlbumStandAnchor`).
- Stubs at the end of `AMemoryRoomManager.cpp`, `MemoryRoomSelectionComponent.cpp`, `MemoryPhotoActor.cpp` sit in a block marked `// ---- Overnight wave-0 stubs ... ----`: the file's owner replaces them in place.

## From T1 (load flow) — for T9 (manager)

1. In `BeginCoveredReload`: `if (!Flow || !Flow->BeginReload(Reason, Mode, [this]{ ReloadPhotoLibrary(); })) ReloadPhotoLibrary();` with Mode = DarkCover when there are 0 photos, else PrintReveal. Space/Startup reasons and `mr.LoadFlow.Mode 1` are forced to DarkCover inside the flow.
2. In `ProcessGalleryLoadBatch`: `NotifyPhotoReady(ReadyCount, Total)`.
3. In `FinishGalleryLoad`: `NotifyLoadFinished(Total)`; also when 0 photos are found.
4. At the spawn site: when `Flow->ShouldSpawnFaceDown()` is true, spawn the print visible and face-down (it flips itself when its texture lands).
5. Bind `OnPhaseChanged`: on Covering, if `GetMode()==PrintReveal` turn every visible print face-down (`SetPrintFace(Back, true)`), else `HoldDark("LoadFlow", Config.CoverSeconds, nullptr)` on the space subsystem. On Revealing, and on Idle in DarkCover: `ReleaseDark("LoadFlow", Config.RevealSeconds)` (safe to call twice).
6. Do not play LoadCover / LoadReveal / FolderLoaded: the flow plays them.
- Timeouts: load wait 4 s, overall watchdog 7 s. `mr.LoadFlow.Enabled 0` makes `BeginReload` return false.

## From T2a (hand logic) — for T2b (hand glue)

- Each tick, once per hand, ALSO when the hand is lost: `FMRHandPipeline::Tick(const FMRHandFrame& Frame, FMemoryRoomHandIntent& OutIntent)`.
- Fill the frame: `Frame.SetFromKeypoints(S.HandKeyLocations, S.HandKeyRadii)`, then `TimeSeconds`, `bTracked` (full gate from hand-api.md), `Hmd` (world), `Hand`, `bRayHasTarget` (last frame's hover).
- On the press frame the intent's ray is already the one from 80 ms earlier.
- On release: check `ReleasedByTrackingLoss()`; pass that, `&Pipeline.Motion`, held time and head position to `FMRReleaseClassifier::Classify`.
- `SummonPressed()` and `IsInLostGrace()` are accessors; copy them into the intent's `bSummonPressed` / `bInLostGrace` (fields added after T2a branched).
- `EMemoryRoomReleaseKind` has no TrackingLost: tracking loss maps to PlaceInSpace with `FMRReleaseResult::bTrackingLost`.
- Throw, place-in-space and palm-summon default OFF; bind the config structs to `mr.Hands.Throw`, `mr.Hands.PageSwipe`, `mr.Hands.PalmSummon`, `mr.Hands.PlaceInSpace`.

## From T4a (feedback bus) — for T9 and the editor import

- Fallback with no table: PhotoHover -> HoverChime, PhotoGrab -> GrabTone, ScrollWhoosh -> ScrollWhoosh; everything else silent. So call sites can switch to the bus without changing today's sound.
- The table is only set through `SetTable()`; `UMemoryRoomThemeAsset::FeedbackTable` now exists (T0b): the manager passes it at BeginPlay along with `SetThemeFallback`.
- Data table: `UDataTable` with row struct `FMemoryRoomFeedbackRow`, row name = the `EMemoryRoomFeedback` enum member name. Columns: Sounds (array of soft SoundBase, variants; PageFlip index 0 slow, 1 quick, 2 double), Attenuation, Concurrency, VolumeMultiplier 1.0, PitchJitter 0.03, MinIntervalSeconds 0.06, bSpatial true, HapticEffect (soft), HapticAmplitude 0, HapticFrequency 0.5, HapticSeconds 0.
- Bare-hand source gets no haptic; haptics are spaced 40 ms per hand.

## From T8 (space travel) — for T9 and T10

- T9: at the first Startup reveal call `UMemoryRoomSpaceSubsystem::Get(this)->ReleaseDark(UMemoryRoomTravelSubsystem::ArrivalDarkOwner(), RevealSeconds)`. Until someone does, every arrival stays dark until the 8 s watchdog. `IsHoldingDark()` tells the load flow to choose DarkCover at startup.
- T10: `ApplySpace` must handle `EMemoryRoomSpace::AlbumRoom` (today it falls into the meadow / LeaveHallway branch); at BeginPlay read `GetCurrentSpace()` (already AlbumRoom in that map; Meadow or Hallway in the Meadow map). Menu requests are plain `RequestSpace`; travel happens inside. No `OnSpaceChanged` fires on a map change.
- AlbumRoom map needs: game mode `BP_MemoryRoomGameMode`, a player start, exactly one placed `BPMemoryRoomManager`, no copied level blueprint.
- `mr.Spaces.AlbumRoom` (default 1) plus the map package existing makes the space available.

## From T3 / T3b (menu) — for T9

- The folder-window pick ("Use this folder") calls `SelectPhotoAlbumById`, which reloads inside `AMemoryRoomManager.cpp`: route that reload through `BeginCoveredReload(EMemoryRoomLoadReason::Folder)`.
- The Space row lives entirely in the menu actor; the manager adds nothing for it.

## From T7a (print motion) — for T2b, T9, T10, T11

- `FMRPrintFollower::Step(Dt, Target, Eye)`, `MakeEdgeGripTarget`; `FMRPrintFlip` (`bSwapNow` at edge-on); `FMRPrintReturnFlight` (500 ms arc + 120 ms drop; `Album()` preset); `FMRPrintHangSway` (`AddSwing`, `GustGainAt`, `ApplyPose`); `FMRPrintHover`. The photo actor (T7b) wraps these: callers use the actor's print API, not the structs.

## From T6 (clothesline layout) — for T10 (clothesline actor)

- `SetPosts` (or default `BuildCrescentPosts`: 4 posts, radius 300 cm, 150 degrees, rope height 178 cm), then `RebuildFromSizes` (real card sizes) or `Rebuild`.
- Per page and span: `GetPageCount`, `GetSpanCount`, `GetSpanEndpoints(span, start, end)`, `GetSpanSagCm(page, span)`, `GetRopeSamples(page, span, segments, out)` (reserve `out` once).
- Per photo: `GetPhotoRangeOfPage`, `GetPrint(i)`, `GetHomeTransform(i)`, `GetPegPoint(i)`, `GetPegPointAtFraction(i, 0.18 or 0.82)`.
- A span holds about 4 prints of 40 cm, so about 12 per page with 3 spans. **Decision: T10 strings two tiers** (a second set of ropes about 55 cm lower, offset half a print) by running a second layout instance, to show about 24 per page.
- The prop post is 220 cm tall; rope height is 178 cm: sink the post 30 cm into the ground.
- Sag depends on prints assigned, not on prints currently hanging; the actor animates any rebound itself.
