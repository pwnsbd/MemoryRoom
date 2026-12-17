# Bare-hand API in UE 5.9 (verified in engine source, 2026-12-17)

`GetMotionControllerData` / `FXRMotionControllerData` do NOT exist in 5.9. Use this path only.

## Read a hand each tick

```cpp
#include "HeadMountedDisplayFunctionLibrary.h"   // plugin XRBase
#include "HeadMountedDisplayTypes.h"             // module HeadMountedDisplay

FXRHandTrackingState S;
UHeadMountedDisplayFunctionLibrary::GetHandTrackingState(
    WorldContext, EXRSpaceType::UnrealWorldSpace, EControllerHand::Right, S);

const bool bHand = S.bValid
    && S.TrackingStatus == ETrackingStatus::Tracked          // ALWAYS check: last-known poses come back bValid=true when untracked
    && S.HandKeyLocations.Num() == EHandKeypointCount;       // 26
```

- Fields: `HandKeyLocations` (TArray<FVector>, NOT HandKeyPositions), `HandKeyRotations` (TArray<FQuat>), `HandKeyRadii` (TArray<float>).
- Output is Unreal WORLD space, cm (the XRSpaceType argument is ignored by OpenXR).
- Index with `(int32)EHandKeypoint::X`. Order: Palm 0, Wrist 1, ThumbMetacarpal 2, ThumbProximal 3, ThumbDistal 4, ThumbTip 5, IndexMetacarpal 6, IndexProximal 7 (knuckle), IndexIntermediate 8, IndexDistal 9, IndexTip 10, Middle 11-15 (MiddleTip 15), Ring 16-20, Little 21-25.
- Controller pose, if needed: `GetMotionControllerState(World, EXRSpaceType, Hand, EXRControllerPoseType, FXRMotionControllerState&)` gives `ControllerLocation`, `ControllerRotation`.
- Hand versus controller: the gate above. `EXRVisualType` is not in any state struct; `IHandTracker::IsHandTrackingStateValid()` only says the device supports hands.

## Pinch

Meta ISDK pinch strength needs rig components on the pawn; do not depend on it tonight. Compute pinch from the distance ThumbTip to IndexTip with hysteresis, per hand.

## Build.cs

`HeadMountedDisplay`, `XRBase`, `InputCore` (all already in MemoryRoom.Build.cs public deps). `OpenXRHandTracking` / `OpenXRHMD` are not needed.

## Not verified (needs headset)

Whether the Quest build delivers hand data without extra manifest/project settings: no `HandTracking` setting exists in Config/*.ini today. The headset's own hand-tracking toggle must be on.
