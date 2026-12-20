# Contract: hands visible (One system S1)

Branch `feature/hands-visible`, PR into `main`. Behaviour step: merge waits for Pawan's headset verdict.

## Problem (found 2026-12-19, from source)

With bare hands nothing is drawn. The Meta Interaction SDK hand rig (`UIsdkHandRigComponent`, built in `Source/MemoryRoom/Rig/MemoryRoomMetaRig.cpp`) shows its mesh only while its data source says the root pose is connected. `UIsdkFromOpenXRHandDataSource::TickComponent` (plugin, `IsdkDataSourcesOpenXR/Private/DataSources/IsdkFromOpenXRHandDataSource.cpp:130-187`) sets that to `IsHandInteractionProfile && joints tracked`, and `IsHandInteractionProfile` is true only when `GetCurrentInteractionProfile` returns `/interaction_profiles/ext/hand_interaction_ext`.

Nothing enables `XR_EXT_hand_interaction`: the engine OpenXR plugin has no such profile (`OpenXRInput.cpp:401-406`), and the SDK registers only eye gaze as an extension. The Meta XR plugin, which normally does it, is not installed. So the profile is never reported and the rig never connects. The Android manifest already declares hand tracking (checked in the packaged manifest).

## Fix

A new project module `MemoryRoomXR` (`Source/MemoryRoomXR/`, Runtime, LoadingPhase `PostConfigInit`) holding one `IOpenXRExtensionPlugin`, modelled on the engine's `Plugins/Runtime/OpenXRMsftHandInteraction`:

- `GetOptionalExtensions` adds `XR_EXT_HAND_INTERACTION_EXTENSION_NAME` (optional, so PC and other runtimes still start).
- `GetInteractionProfiles` adds key prefix `MRHandInteraction`, path `/interaction_profiles/ext/hand_interaction_ext`, no haptics.
- Registers six FKeys with `EKeys::AddKey`, exactly four `_` tokens each: `MRHandInteraction_{Left,Right}_{Pinch,Grasp,AimActivate}_Axis`.
- `GetInputKeyOverrides` maps each key to its real path, because the engine's name parser cannot produce `pinch_ext`:
  `/user/hand/{left,right}/input/{pinch_ext,grasp_ext,aim_activate_ext}/value`, InteractionProfile `MRHandInteraction`.

Why this is enough: the project has no default mapping contexts, so the engine runs `BuildLegacyActions` (`OpenXRInput.cpp:604-633`), which makes one action per qualifying FKey. The override gives the profile bindings, so `Profile.Bindings.Num() > 0` (`:484`) and the engine suggests the profile, with grip and aim poses added automatically.

Probe: `UMemoryRoomInputComponent` logs `LogMemoryRoom: Interaction profile Left='…' Right='…'` whenever either string changes (not every frame).

## Inputs / outputs

- In: nothing new from game code. No SDK plugin edits (the plugin is git-ignored).
- Out: with controllers down and hands in view, both SDK hands draw and follow the fingers; picking a controller up switches back to the controller hand.

## Errors

- Runtime without the extension (PC, other headsets): extension is optional; game behaves as today.
- If the device still reports another profile with bare hands, the probe line names it; that string decides the next step. Do not patch the SDK's check without that evidence.

## Out of scope

Hand input (S3b), grab, pointer changes, any SDK source change, hand materials.

## Done-check

1. `MemoryRoom Win64 Development` game target builds with unity on; existing automation tests still pass.
2. Android package builds and installs.
3. On the headset (Pawan): bare hands visible in the Meadow and Album Room; controllers still show controller hands; pinch still works. Log shows the profile line switching to `hand_interaction_ext`.
