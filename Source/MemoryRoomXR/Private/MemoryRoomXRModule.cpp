#include "MemoryRoomXRModule.h"
#include "Modules/ModuleManager.h"
#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "MemoryRoomXR"

DEFINE_LOG_CATEGORY_STATIC(LogMemoryRoomXR, Log, All);

IMPLEMENT_MODULE(FMemoryRoomXRModule, MemoryRoomXR);

namespace
{
	const TCHAR* MRXR_KeyCategory = TEXT("MRHandInteraction");
	const TCHAR* MRXR_ProfilePrefix = TEXT("MRHandInteraction");
	const ANSICHAR* MRXR_ProfilePath = "/interaction_profiles/ext/hand_interaction_ext";

	struct FMRXR_KeyDef
	{
		const TCHAR* KeyName;
		const TCHAR* DisplayName;
		const TCHAR* OpenXRPath;
	};

	const FMRXR_KeyDef MRXR_Keys[] =
	{
		{ TEXT("MRHandInteraction_Left_Pinch_Axis"),         TEXT("MRHandInteraction (L) Pinch"),        TEXT("/user/hand/left/input/pinch_ext/value") },
		{ TEXT("MRHandInteraction_Right_Pinch_Axis"),        TEXT("MRHandInteraction (R) Pinch"),        TEXT("/user/hand/right/input/pinch_ext/value") },
		{ TEXT("MRHandInteraction_Left_Grasp_Axis"),         TEXT("MRHandInteraction (L) Grasp"),        TEXT("/user/hand/left/input/grasp_ext/value") },
		{ TEXT("MRHandInteraction_Right_Grasp_Axis"),        TEXT("MRHandInteraction (R) Grasp"),        TEXT("/user/hand/right/input/grasp_ext/value") },
		{ TEXT("MRHandInteraction_Left_AimActivate_Axis"),   TEXT("MRHandInteraction (L) Aim Activate"), TEXT("/user/hand/left/input/aim_activate_ext/value") },
		{ TEXT("MRHandInteraction_Right_AimActivate_Axis"),  TEXT("MRHandInteraction (R) Aim Activate"), TEXT("/user/hand/right/input/aim_activate_ext/value") },
	};
}

void FMemoryRoomXRModule::StartupModule()
{
	RegisterOpenXRExtensionModularFeature();

	EKeys::AddMenuCategoryDisplayInfo(FName(MRXR_KeyCategory), LOCTEXT("MRHandInteractionSubCategory", "MemoryRoom Hand Interaction"), TEXT("GraphEditor.PadEvent_16x"));

	for (const FMRXR_KeyDef& Def : MRXR_Keys)
	{
		EKeys::AddKey(FKeyDetails(FKey(Def.KeyName), FText::FromString(Def.DisplayName),
			FKeyDetails::GamepadKey | FKeyDetails::Axis1D | FKeyDetails::NotBlueprintBindableKey, FName(MRXR_KeyCategory)));
	}

	UE_LOG(LogMemoryRoomXR, Log, TEXT("MemoryRoomXR: registered XR_EXT_hand_interaction"));
}

void FMemoryRoomXRModule::ShutdownModule()
{
	UnregisterOpenXRExtensionModularFeature();
}

bool FMemoryRoomXRModule::GetOptionalExtensions(TArray<const ANSICHAR*>& OutExtensions)
{
	OutExtensions.Add(XR_EXT_HAND_INTERACTION_EXTENSION_NAME);
	return true;
}

bool FMemoryRoomXRModule::GetInteractionProfiles(XrInstance InInstance, TArray<FString>& OutKeyPrefixes, TArray<XrPath>& OutPaths, TArray<bool>& OutHasHaptics)
{
	XrPath OutPath = XR_NULL_PATH;
	const XrResult Result = xrStringToPath(InInstance, MRXR_ProfilePath, &OutPath);
	if (Result != XR_SUCCESS)
	{
		return false;
	}
	OutKeyPrefixes.Add(MRXR_ProfilePrefix);
	OutHasHaptics.Add(false);
	OutPaths.Add(OutPath);
	return true;
}

bool FMemoryRoomXRModule::GetInputKeyOverrides(TArray<FInputKeyOpenXRProperties>& OutOverrides)
{
	for (const FMRXR_KeyDef& Def : MRXR_Keys)
	{
		FInputKeyOpenXRProperties Props;
		Props.InputKey = Def.KeyName;
		Props.InteractionProfile = MRXR_ProfilePrefix;
		Props.OpenXRPath = Def.OpenXRPath;
		OutOverrides.Add(Props);
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
