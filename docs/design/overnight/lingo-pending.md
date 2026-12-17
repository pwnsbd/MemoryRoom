Pending Lingo entries from the overnight build of 2026-12-17; log each with log_element, then delete this file.

Source: branch integration/2026-12-17, diffed against feature/time-of-day-menu. Only items found in the new or changed files are listed. Test files are not listed.

## 1. Classes and structs

| area | name | kind | file | description | codeId |
|---|---|---|---|---|---|
| AlbumRoom | AMemoryRoomAlbumBookActor | actor | Source/MemoryRoom/Album/MemoryRoomAlbumBookActor.h | The photo album book in the Album Room; the only thing that places prints there. | AMemoryRoomAlbumBookActor |
| AlbumRoom | AMemoryRoomAlbumRoomAnchor | actor | Source/MemoryRoom/Album/MemoryRoomAlbumRoomAnchor.h | Seats the player in the Album Room and drives its fire lights, fire pops and room tone. | AMemoryRoomAlbumRoomAnchor |
| AlbumRoom | FMemoryRoomAlbumLayout | system | Source/MemoryRoom/Album/MemoryRoomAlbumLayout.h | Lays out the album's photos across the open spread using page templates. | FMemoryRoomAlbumLayout |
| AlbumRoom | FMemoryRoomAlbumTemplateSlot | other | Source/MemoryRoom/Album/MemoryRoomAlbumLayout.h | One photo slot on a page template, positioned in spread centimetres. | FMemoryRoomAlbumTemplateSlot |
| AlbumRoom | FMemoryRoomAlbumTemplate | other | Source/MemoryRoom/Album/MemoryRoomAlbumLayout.h | A page template: the set of slots that one spread uses. | FMemoryRoomAlbumTemplate |
| AlbumRoom | FMemoryRoomAlbumSettings | other | Source/MemoryRoom/Album/MemoryRoomAlbumLayout.h | The album's numbers, in centimetres unless named otherwise. | FMemoryRoomAlbumSettings |
| AlbumRoom | FMemoryRoomAlbumPlacement | other | Source/MemoryRoom/Album/MemoryRoomAlbumLayout.h | Where one photo sits on its spread. | FMemoryRoomAlbumPlacement |
| Meadow | AMemoryRoomClotheslineActor | actor | Source/MemoryRoom/Space/MemoryRoomClotheslineActor.h | Draws the Meadow clothesline rope and its pegs; every position comes from the layout. | AMemoryRoomClotheslineActor |
| Meadow | FMemoryRoomClotheslineLayout | system | Source/MemoryRoom/Core/MemoryRoomClotheslineLayout.h | Places each print on the clothesline rope and computes the sag. | FMemoryRoomClotheslineLayout |
| Meadow | FMemoryRoomClotheslineSettings | other | Source/MemoryRoom/Core/MemoryRoomClotheslineLayout.h | The clothesline's numbers, in centimetres. | FMemoryRoomClotheslineSettings |
| Meadow | FMemoryRoomClotheslinePrint | other | Source/MemoryRoom/Core/MemoryRoomClotheslineLayout.h | One print's resting place on the line. | FMemoryRoomClotheslinePrint |
| Shared | FMemoryRoomManagerOvernightSpaces | system | Source/MemoryRoom/Space/MemoryRoomClotheslineActor.h | Overnight space wiring on the manager; creates the clothesline and album anchors on first use (defined in Space/MemoryRoomManagerSpaces.cpp). | FMemoryRoomManagerOvernightSpaces |
| Shared | FMemoryRoomManagerOvernightFlow | system | Source/MemoryRoom/AMemoryRoomManager.h | Load-flow hooks on the manager (defined in AMemoryRoomManager.cpp); reloads the photo library behind the cover. | FMemoryRoomManagerOvernightFlow |
| Feedback | UMemoryRoomFeedbackSubsystem | system | Source/MemoryRoom/Feedback/MemoryRoomFeedbackSubsystem.h | The feedback bus: every sound and haptic event goes through it, looked up in the feedback table. | UMemoryRoomFeedbackSubsystem |
| Feedback | FMemoryRoomFeedbackStats | other | Source/MemoryRoom/Feedback/MemoryRoomFeedbackSubsystem.h | Counters of what the feedback bus did with its calls, for tests and logs. | FMemoryRoomFeedbackStats |
| Feedback | FMemoryRoomFeedbackSubsystemState | other | Source/MemoryRoom/Feedback/MemoryRoomFeedbackSubsystem.h | Private bus state (debounce times, haptic spacing per hand); defined in the .cpp. | FMemoryRoomFeedbackSubsystemState |
| Feedback | FMemoryRoomFeedbackRow | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | One row of the feedback table: sound variants and a haptic for one event. | FMemoryRoomFeedbackRow |
| Feedback | FMemoryRoomFeedbackContext | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | Payload for every feedback event: world position and hand. | FMemoryRoomFeedbackContext |
| FirstRun | AMemoryRoomFirstRunActor | actor | Source/MemoryRoom/Flow/MemoryRoomFirstRunActor.h | Shows the first-run hint cards once, unless disabled or already done. | AMemoryRoomFirstRunActor |
| FirstRun | UMemoryRoomFirstRunSubsystem | system | Source/MemoryRoom/Flow/MemoryRoomFirstRunActor.h | Spawns the first-run actor once per game world. | UMemoryRoomFirstRunSubsystem |
| FirstRun | UMemoryRoomFirstRunSaveGame | other | Source/MemoryRoom/Flow/MemoryRoomFirstRunActor.h | Saves the first-run-done flag in save slot MemoryRoomFirstRun. | UMemoryRoomFirstRunSaveGame |
| LoadFlow | UMemoryRoomLoadFlowSubsystem | system | Source/MemoryRoom/Flow/MemoryRoomLoadFlowSubsystem.h | Runs the covered photo reload: cover, clear, load, reveal. | UMemoryRoomLoadFlowSubsystem |
| LoadFlow | FMRLoadFlowMachine | system | Source/MemoryRoom/Flow/MemoryRoomLoadFlowMachine.h | Pure state machine behind the load flow; tells its owner what to do, in order. | FMRLoadFlowMachine |
| LoadFlow | FMRLoadFlowEvent | other | Source/MemoryRoom/Flow/MemoryRoomLoadFlowMachine.h | One event the load-flow machine reports to its owner. | FMRLoadFlowEvent |
| LoadFlow | FMemoryRoomLoadFlowSubsystemState | other | Source/MemoryRoom/Flow/MemoryRoomLoadFlowSubsystem.h | Private run state of the load flow; defined in the .cpp. | FMemoryRoomLoadFlowSubsystemState |
| LoadFlow | FMemoryRoomLoadFlowConfig | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | Timing of one covered reload. | FMemoryRoomLoadFlowConfig |
| Hands | UMemoryRoomHandInputComponent | component | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.h | Bare-hand input on the player pawn; drives the photo pointer, grabs, releases and page swipes. | UMemoryRoomHandInputComponent |
| Hands | FMRHandSummonFold | other | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.h | Folds a held palm summon into one menu toggle. | FMRHandSummonFold |
| Hands | FMRNearTakeRule | other | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.h | Near-take rule: a pinch within 6 cm of a print, or 12 cm of its face centre. | FMRNearTakeRule |
| Hands | FMRHandFrame | other | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | One hand's world-space tracking data for one tick. | FMRHandFrame |
| Hands | FMRMotionHistory | other | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | Fixed-size ring of recent hand positions and times. | FMRMotionHistory |
| Hands | FMRPinchConfig | other | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | Thresholds for one pinch recognizer, in centimetres at scale 1. | FMRPinchConfig |
| Hands | FMRPinchOutput | other | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | What one pinch recognizer reports each tick. | FMRPinchOutput |
| Hands | FMRPinchRecognizer | system | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | Pinch state machine, one per hand. | FMRPinchRecognizer |
| Hands | FMRRay | other | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | A ray with a validity flag, used for hand aim. | FMRRay |
| Hands | FMRAimRayConfig | other | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | Settings for the hand aim ray. | FMRAimRayConfig |
| Hands | FMRAimRay | system | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | Shoulder-to-knuckle aim ray, smoothed, with a rewind buffer. | FMRAimRay |
| Hands | FMRHandPipeline | system | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | Whole per-hand pipeline; the one call the input glue makes each tick. | FMRHandPipeline |
| Hands | FMRReleaseConfig | other | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Thresholds for the release classifier. | FMRReleaseConfig |
| Hands | FMRReleaseInput | other | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Inputs to the release classifier, including the page plane. | FMRReleaseInput |
| Hands | FMRReleaseResult | other | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | The classified release kind, with a tracking-loss flag. | FMRReleaseResult |
| Hands | FMRReleaseClassifier | system | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Decides how a grab was released (let go, place in space, throw, pull back, cancel). | FMRReleaseClassifier |
| Hands | FMRPullBackConfig | other | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Settings for the pull-back detector. | FMRPullBackConfig |
| Hands | FMRPullBackOutput | other | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Output of the pull-back detector, including whether it is active. | FMRPullBackOutput |
| Hands | FMRPullBackDetector | system | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Detects a pull-back gesture on a thrown, enlarged print. | FMRPullBackDetector |
| AlbumRoom | FMRPageFrame | other | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | The open album spread as a frame: origin at its centre, X across the pages. | FMRPageFrame |
| AlbumRoom | FMRPageSwipeConfig | other | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Settings for the fingertip page swipe. | FMRPageSwipeConfig |
| AlbumRoom | FMRPageSwipeDetector | system | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Detects fingertip brushes across the page: right to left turns forward, left to right turns back. | FMRPageSwipeDetector |
| Hands | FMemoryRoomSelectionOvernightState | other | Source/MemoryRoom/MemoryRoomSelectionComponent.h | Per-hand overnight state (pointer overrides, motion history, hover dwell); defined in the .cpp. | FMemoryRoomSelectionOvernightState |
| Shared | FMemoryPhotoPrintMotionState | other | Source/MemoryRoom/MemoryPhotoActor.h | A print's own motion state (follower, flip, settle, return flight, sway); defined in the .cpp. | FMemoryPhotoPrintMotionState |
| Shared | FMRPrintFollowerConfig | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Settings for the held print follower. | FMRPrintFollowerConfig |
| Shared | FMRPrintFollower | system | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Makes a held print follow the hand, tilted toward the eyes. | FMRPrintFollower |
| Shared | FMRPrintSettleConfig | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Settings for the settle motion. | FMRPrintSettleConfig |
| Shared | FMRPrintMotionStep | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | One step of a print's motion output. | FMRPrintMotionStep |
| Shared | FMRPrintSettle | system | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Soft overshoot settle where a print lands, then comes back onto its target. | FMRPrintSettle |
| Shared | FMRPrintFlipConfig | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Durations for the print's flip to front and to back. | FMRPrintFlipConfig |
| Shared | FMRPrintFlipStep | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | One step of a print flip. | FMRPrintFlipStep |
| Shared | FMRPrintFlip | system | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | The 180 degree flip of a print about its vertical axis. | FMRPrintFlip |
| Shared | FMRPrintArcConfig | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Settings for an arc flight. | FMRPrintArcConfig |
| Shared | FMRPrintArcFlight | system | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | A flight from one transform to another along an arc lifted at its middle. | FMRPrintArcFlight |
| Shared | FMRPrintReturnConfig | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Settings for the return flight home. | FMRPrintReturnConfig |
| Shared | FMRPrintReturnFlight | system | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | An arc to just above the print's slot, then a short drop into it. | FMRPrintReturnFlight |
| Shared | FMRPrintHangSwayConfig | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Settings for the clothesline sway. | FMRPrintHangSwayConfig |
| Shared | FMRPrintHangPose | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | The pose of a hanging print. | FMRPrintHangPose |
| Shared | FMRPrintHangSway | system | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | A hanging print's wind sway and pendulum swing, capped at 8 degrees. | FMRPrintHangSway |
| Shared | FMRPrintHoverConfig | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Settings for the hover lift and grow. | FMRPrintHoverConfig |
| Shared | FMRPrintHover | system | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Hover lift and grow of a print, eased in and out. | FMRPrintHover |
| Shared | FMemoryRoomHandIntent | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | What controllers and bare hands both produce each frame. | FMemoryRoomHandIntent |
| Shared | FMemoryRoomPhotoHome | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | Where a print belongs; set only by the manager's layout pass. | FMemoryRoomPhotoHome |
| Shared | UMemoryRoomTravelSubsystem | system | Source/MemoryRoom/Space/MemoryRoomTravelSubsystem.h | Carries the chosen space across a map change. | UMemoryRoomTravelSubsystem |
| Shared | FMemoryRoomPendingArrival | other | Source/MemoryRoom/Space/MemoryRoomTravelSubsystem.h | What the next world should show when it opens, and whether it starts dark. | FMemoryRoomPendingArrival |
| Shared | FMemoryRoomStartupInput | other | Source/MemoryRoom/Space/MemoryRoomTravelSubsystem.h | What the space subsystem knows when a world opens. | FMemoryRoomStartupInput |
| Shared | FMemoryRoomStartupDecision | other | Source/MemoryRoom/Space/MemoryRoomTravelSubsystem.h | What the space subsystem does when a world opens. | FMemoryRoomStartupDecision |
| Shared | FMemoryRoomSpaceRules | system | Source/MemoryRoom/Space/MemoryRoomTravelSubsystem.h | Pure space rules (fallbacks, travel need, dark-hold watchdog) that the subsystems and tests share. | FMemoryRoomSpaceRules |
| Shared | FMemoryRoomSpaceOvernightState | other | Source/MemoryRoom/Space/MemoryRoomSpaceSubsystem.h | Dark holds and map travel state; defined in the .cpp. | FMemoryRoomSpaceOvernightState |

## 2. Enums and members

| area | name | kind | file | description | codeId |
|---|---|---|---|---|---|
| AlbumRoom | EMemoryRoomAlbumSlotSize | state | Source/MemoryRoom/Album/MemoryRoomAlbumLayout.h | How big an album slot wants its photo: Hero, Medium or Small. | EMemoryRoomAlbumSlotSize (Hero, Medium, Small) |
| Shared | EMemoryRoomSpace | state | Source/MemoryRoom/Space/MemoryRoomSpaceSubsystem.h | Appended member AlbumRoom: the seated album room, on its own map (saves store the number, so never reorder). | EMemoryRoomSpace::AlbumRoom |
| Menu | EMemoryRoomMenuAction | other | Source/MemoryRoom/MemoryRoomMenuActor.h | Appended members SpaceMeadow, SpaceHallway, SpaceAlbumRoom: the Space row chips on the Atmosphere tab. | EMemoryRoomMenuAction::SpaceMeadow / SpaceHallway / SpaceAlbumRoom |
| Shared | EMemoryRoomPointerSource | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | Who is pointing: None, Controller or Hand. | EMemoryRoomPointerSource |
| Shared | EMemoryRoomReleaseKind | state | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | How a grab ended: Auto, LetGo, PlaceInSpace, ThrowEnlarge, PullBack or Cancel. | EMemoryRoomReleaseKind |
| Shared | EMemoryRoomPrintState | state | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | A print's own state: Home, Held, Returning, Placed or Enlarged. | EMemoryRoomPrintState |
| Shared | EMemoryRoomPrintFace | state | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | Which face a print shows: Front, Back or Flipping. | EMemoryRoomPrintFace |
| LoadFlow | EMemoryRoomLoadPhase | state | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | Load-flow phase: Idle, Covering, Clearing, Loading or Revealing. | EMemoryRoomLoadPhase |
| LoadFlow | EMemoryRoomLoadReason | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | Why a load runs: Album, Folder, Space or Startup. | EMemoryRoomLoadReason |
| LoadFlow | EMemoryRoomLoadMode | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | How the cover works: PrintReveal (prints flip as textures land) or DarkCover (dark card). | EMemoryRoomLoadMode |
| Feedback | EMemoryRoomFeedback | other | Source/MemoryRoom/Shared/MemoryRoomOvernightTypes.h | Every feedback event (append only). Members: None, PhotoHover, PhotoGrab, PhotoLetGo, PhotoSettle, PhotoReturn, PhotoThrowEnlarge, PhotoPullBack, PrintFlip, PinchDown, PinchUp, ScrollWhoosh, MenuHover, MenuPress, MenuTouch, PageFlip, AlbumOpen, AlbumClose, FolderLoaded, LoadCover, LoadReveal, SpaceEnter, HintAppear, Error. Row names in the feedback table match these. | EMemoryRoomFeedback |
| LoadFlow | EMRLoadFlowEventType | other | Source/MemoryRoom/Flow/MemoryRoomLoadFlowMachine.h | Load-flow event kinds: Phase, Swap, Summary. | EMRLoadFlowEventType |
| Hands | EMRPinchState | state | Source/MemoryRoom/Interaction/MemoryRoomHandSignals.h | Pinch states: NoHand, Open, PinchCandidate, Pinched, ReleaseCandidate, HeldLost. | EMRPinchState |
| AlbumRoom | EMRPageSwipe | other | Source/MemoryRoom/Interaction/MemoryRoomReleaseLogic.h | Page swipe result: None, Next or Prev. | EMRPageSwipe |
| Shared | EMRPrintEase | other | Source/MemoryRoom/Print/MemoryRoomPrintMotion.h | Easing curves for print motion: Linear, OutCubic, InOutCubic. | EMRPrintEase |

## 3. Console variables and commands

| area | name | kind | file | description | codeId |
|---|---|---|---|---|---|
| Meadow | mr.Meadow.Layout (int, default 0) | other | Source/MemoryRoom/AMemoryRoomManager.cpp | Meadow layout: 0 is the vine spiral, 1 is the clothesline. | CVarMRMgrB_MeadowLayout |
| AlbumRoom | mr.Album.Enabled (int, default 1) | other | Source/MemoryRoom/Album/MemoryRoomAlbumRoomAnchor.cpp | 1 spawns the photo album book in the Album Room; 0 seats the player with no book. | CVarMRAlbumAnchor_Enabled |
| AlbumRoom | mr.Album.SeatedEyeCm (float, default 120) | other | Source/MemoryRoom/Album/MemoryRoomAlbumRoomAnchor.cpp | Eye height above the seat in the Album Room, in cm; 0 leaves the height alone. | CVarMRAlbumAnchor_SeatedEyeCm |
| AlbumRoom | mr.Album.Ambience (int, default 1) | other | Source/MemoryRoom/Album/MemoryRoomAlbumRoomAnchor.cpp | 1 plays the fire flicker, fire pops and room tone; 0 is silent with steady lights. | CVarMRAlbumAnchor_Ambience |
| Feedback | mr.Feedback.Enabled (int, default 1) | other | Source/MemoryRoom/Feedback/MemoryRoomFeedbackSubsystem.cpp | 1 routes sounds and haptics through the feedback bus; 0 plays the old theme cues. | CVarMRFeedback_Enabled |
| Feedback | mr.Feedback.Haptics (int, default 1) | other | Source/MemoryRoom/Feedback/MemoryRoomFeedbackSubsystem.cpp | 1 plays controller haptics through the bus; 0 is sound only. | CVarMRFeedback_Haptics |
| Feedback | mr.Feedback.HapticGain (float, default 0.6) | other | Source/MemoryRoom/Feedback/MemoryRoomFeedbackSubsystem.cpp | Scales every haptic amplitude the bus plays. | CVarMRFeedback_HapticGain |
| FirstRun | mr.FirstRun.Enabled (int, default 1) | other | Source/MemoryRoom/Flow/MemoryRoomFirstRunActor.cpp | 1 shows the first-run hint cards once; 0 never shows them. | MRFirstRun_CVarEnabled |
| FirstRun | mr.FirstRun.Reset (command) | other | Source/MemoryRoom/Flow/MemoryRoomFirstRunActor.cpp | Clears the saved first-run-done flag so the hint cards show again. | MRFirstRun_CmdReset |
| LoadFlow | mr.LoadFlow.Enabled (int, default 1) | other | Source/MemoryRoom/Flow/MemoryRoomLoadFlowSubsystem.cpp | 1 runs the cover photo reload through the load flow; 0 reloads directly. | CVarMRLoadFlow_Enabled |
| LoadFlow | mr.LoadFlow.Mode (int, default 0) | other | Source/MemoryRoom/Flow/MemoryRoomLoadFlowSubsystem.cpp | 0 is PrintReveal (prints flip back as textures land); 1 is DarkCover. | CVarMRLoadFlow_Mode |
| LoadFlow | mr.LoadFlow.MinReady (int, default 8) | other | Source/MemoryRoom/Flow/MemoryRoomLoadFlowSubsystem.cpp | Photos that must be ready before the reveal starts. | CVarMRLoadFlow_MinReady |
| Hands | mr.Hands.Enabled (int, default 1) | other | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.cpp | 1 lets bare hands drive the photo pointer; 0 leaves controllers as before. | CVarMRHandIn_Enabled |
| Hands | mr.Hands.Throw (int, default 0) | other | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.cpp | A flick up on release throws the print to enlarge it. Off until tuned in the headset. | CVarMRHandIn_Throw |
| AlbumRoom | mr.Hands.PageSwipe (int, default 0) | other | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.cpp | A fingertip swipe across an album page flips it. Off until tuned. | CVarMRHandIn_PageSwipe |
| Hands | mr.Hands.PalmSummon (int, default 0) | other | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.cpp | Palm up with a pinch held 400 ms toggles the menu. Off until tuned. | CVarMRHandIn_PalmSummon |
| Hands | mr.Hands.PlaceInSpace (int, default 0) | other | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.cpp | A still release away from the head leaves the print in the air; 0 sends it home. | CVarMRHandIn_PlaceInSpace |
| Hands | mr.HandDebug (int, default 0) | other | Source/MemoryRoom/Interaction/MemoryRoomHandInputComponent.cpp | 1 draws each hand's ray, pinch point, pinch gap and last release. | CVarMRHandIn_Debug |
| Shared | mr.Print.Enabled (int, default 1) | other | Source/MemoryRoom/MemoryPhotoActor.cpp | 1 makes photos physical prints (border, thickness, back, flip, follow, return, sway); 0 is the bare photo. | CVarMRPhotoPrint_Enabled |
| Menu | mr.Menu.GlassAlpha (float, default 0.88) | other | Source/MemoryRoom/MemoryRoomMenuActor.cpp | Opacity of the glass menu body, clamped to 0.3 to 1.0. | CVarMRMenuT3_GlassAlpha |
| AlbumRoom | mr.Spaces.AlbumRoom (int, default 1) | other | Source/MemoryRoom/Space/MemoryRoomSpaceSubsystem.cpp | 1 lets the Album Room be chosen; 0 falls requests and a saved Album Room back to the Meadow. | CVarMRSpaces_AlbumRoom |

## 4. Log categories

| area | name | kind | file | description | codeId |
|---|---|---|---|---|---|
| Feedback | LogMemoryRoomFeedback | other | Source/MemoryRoom/Feedback/MemoryRoomFeedbackSubsystem.h (declared), Source/MemoryRoom/Feedback/MemoryRoomFeedbackSubsystem.cpp (defined) | Log category for the feedback bus. | LogMemoryRoomFeedback |
| LoadFlow | LogMemoryRoomFlow | other | Source/MemoryRoom/Flow/MemoryRoomLoadFlowSubsystem.h (declared), Source/MemoryRoom/Flow/MemoryRoomLoadFlowSubsystem.cpp (defined) | Log category for the load flow. | LogMemoryRoomFlow |

## 5. Delegates and events

| area | name | kind | file | description | codeId |
|---|---|---|---|---|---|
| LoadFlow | FMemoryRoomLoadPhaseChanged | signal | Source/MemoryRoom/Flow/MemoryRoomLoadFlowSubsystem.h | Fires when the load-flow phase changes, with the new phase and the reason. | FMemoryRoomLoadPhaseChanged |
| Hands | FMemoryRoomPhotoGrabbed | signal | Source/MemoryRoom/MemoryRoomSelectionComponent.h | Fires when a hand grabs a photo. | FMemoryRoomPhotoGrabbed |
| Hands | FMemoryRoomPhotoReleased | signal | Source/MemoryRoom/MemoryRoomSelectionComponent.h | Fires when a hand releases a photo, with the release kind. | FMemoryRoomPhotoReleased |

## 6. Actor tags

| area | name | kind | file | description | codeId |
|---|---|---|---|---|---|
| AlbumRoom | AlbumRoomSeat | trigger | Source/MemoryRoom/Album/MemoryRoomAlbumRoomAnchor.cpp | Tag on the target point where the player is seated in the Album Room. | AlbumRoomSeat |
| AlbumRoom | AlbumStandAnchor | trigger | Source/MemoryRoom/Album/MemoryRoomAlbumRoomAnchor.cpp | Tag on the anchor point of the album stand. | AlbumStandAnchor |
| AlbumRoom | FireLight | trigger | Source/MemoryRoom/Album/MemoryRoomAlbumRoomAnchor.cpp | Tag on the light actors the anchor flickers as fire light. | FireLight |
| Meadow | ClotheslineAnchor | trigger | Source/MemoryRoom/Space/MemoryRoomManagerSpaces.cpp | Tag on the level-placed actors that mark where the clothesline posts stand. | ClotheslineAnchor |

## 7. Assets

| area | name | kind | file | description | codeId |
|---|---|---|---|---|---|
| AlbumRoom | /Game/Maps/AlbumRoom | asset | Content/Maps/AlbumRoom.umap | The Album Room map: a seated room with the album on its stand. | /Game/Maps/AlbumRoom |
| Feedback | /Game/Audio/Overnight/DT_MemoryRoomFeedback | asset | Content/Audio/Overnight/DT_MemoryRoomFeedback.uasset | Data table of feedback rows (FMemoryRoomFeedbackRow), one per EMemoryRoomFeedback name. | DT_MemoryRoomFeedback |
| AlbumRoom | /Game/AlbumRoom asset folders | asset | Content/AlbumRoom/Materials (66 files), Content/AlbumRoom/Meshes (19 files) | Album Room materials and meshes; 85 files in all. Includes SM_AR_ShelfBooks, SM_MR_AlbumClosed, SM_MR_AlbumOpen_Left. | AlbumRoom |
| AlbumRoom | AMB_Album_FireLoop | sfx | Content/Audio/Overnight/AMB/AMB_Album_FireLoop.uasset | Fire loop that plays at the Album Room fire. | /Game/Audio/Overnight/AMB/AMB_Album_FireLoop.AMB_Album_FireLoop |
| AlbumRoom | AMB_Album_RoomTone | sfx | Content/Audio/Overnight/AMB/AMB_Album_RoomTone.uasset | 2D room tone for the Album Room. | /Game/Audio/Overnight/AMB/AMB_Album_RoomTone.AMB_Album_RoomTone |
| AlbumRoom | SFX_Fire_Pop_01 to SFX_Fire_Pop_05 | sfx | Content/Audio/Overnight/SFX_Fire/ | Fire pops, played every 6 to 20 seconds in the Album Room. | /Game/Audio/Overnight/SFX_Fire/SFX_Fire_Pop_01.SFX_Fire_Pop_01 (and 02 to 05) |
| Shared | Content/Audio/Overnight sound folders | sfx | Content/Audio/Overnight/ | Overnight sound folders and file counts: AMB 4, SFX_Album 16, SFX_Fire 5, SFX_Meadow 2, SFX_Peg 4, SFX_Photo 21, SFX_Print 3, SFX_Prop 2, SFX_Rope 1, SFX_Transition 4, SFX_UI 13 (75 files, plus DT_MemoryRoomFeedback). | Audio/Overnight |

Notes for the logger:
- Class path used to spawn the Album Room anchor: /Script/MemoryRoom.MemoryRoomAlbumRoomAnchor (Source/MemoryRoom/Space/MemoryRoomManagerSpaces.cpp). Class path used to create the hand input component: /Script/MemoryRoom.MemoryRoomHandInputComponent (Source/MemoryRoom/AMemoryRoomManager.cpp).
- Feedback row struct: /Script/MemoryRoom.MemoryRoomFeedbackRow (Source/MemoryRoom/MemoryRoomThemeAsset.h).
- The "LoadFlow" string in AMemoryRoomManager.cpp is a release owner name for the dark hold, not a tag, and is not listed.
